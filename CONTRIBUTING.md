# Contributing

Reports from real printers are the most useful thing you can send. If you print
with this driver, open an issue saying which model and distro, whether it
worked or not.

## Reporting a problem

Use the bug report form. It asks for the printer model, your distro, the
settings you used, and the job's lines from the CUPS log. To get those lines:

```sh
sudo cupsctl --debug-logging
lp -d Munbyn label.pdf
sudo grep "Job" /var/log/cups/error_log | tail -100
sudo cupsctl --no-debug-logging
```

## Changing the code

- `rastertomunbyn.c` is the whole filter. Keep it plain C with no dependency
  beyond libcups.
- The two `.ppd` files hold the label sizes and settings. A setting added to
  one goes in both.
- Before opening a pull request, run the build and the smoke test:

  ```sh
  ./build-deb.sh amd64
  ./test/smoke.sh amd64
  ```

  The smoke test prints `test/label.pdf` through a real CUPS queue in a
  container and checks the commands that would reach the printer. Add a check
  there for anything you change. CI runs the same two commands for amd64 and
  arm64.

## Adding a printer model

Open an issue first with the model name and its resolution. A model that
speaks TSPL usually needs only a new `.ppd`; say what the official driver sends
if you can capture it.

## Releases

Pushing a tag such as `v0.2.0` builds both packages and attaches them to a
GitHub release.
