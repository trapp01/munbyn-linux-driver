/*
 * rastertomunbyn: CUPS filter for Munbyn ITPP941-family label printers.
 *
 * Reads CUPS raster (stdin, or the file in argv[6]) and writes TSPL to stdout,
 * one BITMAP per page. Settings come from the queue's PPD and the job options.
 * The command sequence matches what Munbyn's macOS driver sends.
 *
 * Copyright (c) 2026 Matthew Trapp
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include <cups/cups.h>
#include <cups/ppd.h>
#include <cups/raster.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* 8-bit grey below this prints black. */
#define BLACK_BELOW 201

static volatile sig_atomic_t canceled = 0;

static void cancel_job(int sig)
{
  (void)sig;
  canceled = 1;
}

/* The marked choice of a PPD option, or NULL when there is no PPD or option. */
static const char *choice(ppd_file_t *ppd, const char *option)
{
  ppd_choice_t *c = ppd ? ppdFindMarkedChoice(ppd, option) : NULL;
  return c ? c->choice : NULL;
}

static int choice_int(ppd_file_t *ppd, const char *option, int fallback)
{
  const char *c = choice(ppd, option);
  return c ? atoi(c) : fallback;
}

static int is_dark(const cups_page_header2_t *h, const unsigned char *page,
                   unsigned x, unsigned y)
{
  const unsigned char *row = page + (size_t)y * h->cupsBytesPerLine;
  int black_is_high = h->cupsColorSpace == CUPS_CSPACE_K;

  if (h->cupsBitsPerPixel == 8)
    return black_is_high ? row[x] > 255 - BLACK_BELOW : row[x] < BLACK_BELOW;

  int bit = (row[x / 8] >> (7 - x % 8)) & 1;
  return black_is_high ? bit : !bit;
}

/* Media, darkness and speed commands that precede each label's bitmap. */
static void write_setup(ppd_file_t *ppd, unsigned width, unsigned height,
                        unsigned dots_per_mm)
{
  const char *tracking = choice(ppd, "MediaTracking");
  const char *darkness = choice(ppd, "Darkness");
  const char *speed = choice(ppd, "PrintSpeed");
  int gap_height = choice_int(ppd, "GapHeight", 3);
  int gap_offset = choice_int(ppd, "GapOffset", 0);

  /* A run of NULs flushes any half-received command left in the printer. */
  for (int i = 0; i < 200; i++)
    putchar(0);

  printf("SIZE %u mm,%u mm\r\n", (width + dots_per_mm - 1) / dots_per_mm,
         (height + dots_per_mm - 1) / dots_per_mm);
  printf("REFERENCE %d,%d\r\n",
         choice_int(ppd, "HorizontalOffset", 0) * (int)dots_per_mm,
         choice_int(ppd, "VerticalOffset", 0) * (int)dots_per_mm);

  if (tracking && !strcmp(tracking, "Continuous"))
    printf("GAP 0 mm,0 mm\r\n");
  else if (tracking && !strcmp(tracking, "BLine"))
    printf("BLINE %d mm,%d mm\r\n", gap_height, gap_offset);
  else if (tracking)
    printf("GAP %d mm,%d mm\r\n", gap_height, gap_offset);

  if (darkness && strcmp(darkness, "Default"))
    printf("DENSITY %d\r\n", atoi(darkness));
  if (speed && strcmp(speed, "Default"))
    printf("SPEED %d\r\n", atoi(speed));

  printf("SETC AUTODOTTED OFF\r\n");
  printf("SETC PAUSEKEY ON\r\n");
  printf("SETC WATERMARK OFF\r\n");
  printf("CLS\r\n");
}

/*
 * Writes one page as a TSPL BITMAP. `rotate` is the PPD's Rotate choice:
 * 0 = none, 1 = 180, 2 = 90, 3 = 270 degrees. TSPL bitmaps use 0 for black.
 */
static void write_page(ppd_file_t *ppd, const cups_page_header2_t *h,
                       const unsigned char *page)
{
  int rotate = choice_int(ppd, "Rotate", 0);
  unsigned w = h->cupsWidth, ht = h->cupsHeight;
  unsigned out_w = rotate >= 2 ? ht : w;
  unsigned out_h = rotate >= 2 ? w : ht;
  unsigned out_bytes = (out_w + 7) / 8;
  unsigned dots_per_mm = (h->HWResolution[0] * 10 + 127) / 254;

  write_setup(ppd, out_w, out_h, dots_per_mm);
  printf("BITMAP 0,0,%u,%u,1,", out_bytes, out_h);

  for (unsigned y = 0; y < out_h; y++)
  {
    for (unsigned b = 0; b < out_bytes; b++)
    {
      unsigned char dark = 0;

      for (unsigned bit = 0; bit < 8; bit++)
      {
        unsigned x = b * 8 + bit, sx, sy;

        if (x >= out_w)
          break;

        switch (rotate)
        {
          case 1:  sx = w - 1 - x; sy = ht - 1 - y; break;
          case 2:  sx = y;         sy = ht - 1 - x; break;
          case 3:  sx = w - 1 - y; sy = x;          break;
          default: sx = x;         sy = y;          break;
        }

        if (is_dark(h, page, sx, sy))
          dark |= 0x80 >> bit;
      }

      putchar((unsigned char)~dark);
    }
  }

  printf("\nPRINT 1,1\r\n");
  fflush(stdout);
}

int main(int argc, char *argv[])
{
  if (argc < 6 || argc > 7)
  {
    fprintf(stderr, "Usage: %s job-id user title copies options [file]\n", argv[0]);
    return 1;
  }

  int fd = 0;
  if (argc == 7 && (fd = open(argv[6], O_RDONLY)) < 0)
  {
    fprintf(stderr, "ERROR: Unable to open raster file %s\n", argv[6]);
    return 1;
  }

  signal(SIGPIPE, SIG_IGN);
  signal(SIGTERM, cancel_job);

  /* No PPD (a queue set up some other way) prints with the printer's own settings. */
  ppd_file_t *ppd = getenv("PPD") ? ppdOpenFile(getenv("PPD")) : NULL;
  if (ppd)
  {
    cups_option_t *options = NULL;
    int num_options = cupsParseOptions(argv[5], 0, &options);

    ppdMarkDefaults(ppd);
    cupsMarkOptions(ppd, num_options, options);
    cupsFreeOptions(num_options, options);
  }

  cups_raster_t *ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
  cups_page_header2_t header;
  int pages = 0;

  while (!canceled && cupsRasterReadHeader2(ras, &header))
  {
    if (header.cupsBitsPerPixel != 8 && header.cupsBitsPerPixel != 1)
    {
      fprintf(stderr, "ERROR: Unsupported raster: %u bits per pixel, expected 8 or 1\n",
              header.cupsBitsPerPixel);
      return 1;
    }

    unsigned size = header.cupsBytesPerLine * header.cupsHeight;
    unsigned char *page = malloc(size);

    if (!page || cupsRasterReadPixels(ras, page, size) != size)
    {
      fprintf(stderr, "ERROR: Unable to read page %d from the raster stream\n", pages + 1);
      return 1;
    }

    pages++;
    fprintf(stderr, "PAGE: %d 1\n", pages);
    write_page(ppd, &header, page);
    free(page);
  }

  cupsRasterClose(ras);
  if (ppd)
    ppdClose(ppd);
  if (fd)
    close(fd);

  if (pages == 0)
  {
    fprintf(stderr, "ERROR: No pages were found\n");
    return 1;
  }

  return 0;
}
