#!/bin/sh
# Installs dist/munbyn-itpp941_<arch>.deb in a clean Ubuntu 24.04 container, prints
# test/label.pdf through a real CUPS queue and checks the TSPL that reaches the printer.
# Usage: test/smoke.sh [amd64|arm64]   (needs Docker; run build-deb.sh first)
set -eu

ARCH=${1:-amd64}

if [ "${IN_CONTAINER:-}" != 1 ]; then
  exec docker run --rm --platform "linux/$ARCH" -e IN_CONTAINER=1 \
    -v "$(cd "$(dirname "$0")/.." && pwd)":/src:ro -w /src ubuntu:24.04 test/smoke.sh "$ARCH"
fi

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq "./dist/munbyn-itpp941_${ARCH}.deb" >/dev/null

# A backend that stands in for the USB port and keeps each job's bytes.
mkdir /out
cat > /usr/lib/cups/backend/capture <<'EOF'
#!/bin/sh
[ $# -eq 0 ] && { echo 'direct capture "Unknown" "capture"'; exit 0; }
cat > "/out/job-$1.tspl"
EOF
chmod 700 /usr/lib/cups/backend/capture

/usr/sbin/cupsd
sleep 3
lpadmin -p munbyn -E -v capture:/x -P /usr/share/cups/model/munbyn-itpp941.ppd 2>/dev/null
lpadmin -p munbyn300 -E -v capture:/x -P /usr/share/cups/model/munbyn-itpp941-300dpi.ppd 2>/dev/null

lp -d munbyn test/label.pdf >/dev/null
lp -d munbyn -n 2 -o PageSize=w283h283 -o MediaTracking=Continuous -o Darkness=12 \
  -o PrintSpeed=6 -o HorizontalOffset=2 test/label.pdf >/dev/null
lp -d munbyn300 test/label.pdf >/dev/null

for i in $(seq 1 30); do
  [ -s /out/job-3.tspl ] && break
  sleep 1
done
sleep 1

fail=0
expect() {
  if ! grep -a -q -F "$2" "/out/job-$1.tspl"; then
    echo "FAIL job $1: missing \"$2\""
    fail=1
  fi
}

# The test label has a black block, so a correct bitmap holds thousands of zero bytes.
expect_ink() {
  zeros=$(tr -d '\001-\377' < "/out/job-$1.tspl" | wc -c)
  if [ "$zeros" -lt 5000 ]; then
    echo "FAIL job $1: bitmap looks blank ($zeros zero bytes)"
    fail=1
  fi
}

expect 1 'SIZE 100 mm,150 mm'
expect 1 'REFERENCE 0,0'
expect 1 'GAP 3 mm,0 mm'
expect 1 'DENSITY 8'
expect 1 'SPEED 4'
expect 1 'BITMAP 0,0,100,'
expect 1 'PRINT 1,1'
expect_ink 1

expect 2 'SIZE 100 mm,100 mm'
expect 2 'REFERENCE 16,0'
expect 2 'GAP 0 mm,0 mm'
expect 2 'DENSITY 12'
expect 2 'SPEED 6'
expect_ink 2
if [ "$(grep -a -c -F 'PRINT 1,1' /out/job-2.tspl)" != 2 ]; then
  echo "FAIL job 2: two copies should give two PRINT commands"
  fail=1
fi

expect 3 'SIZE 99 mm,148 mm'
expect 3 'BITMAP 0,0,148,'
expect_ink 3

if [ "$fail" != 0 ]; then
  grep -E 'rastertomunbyn|ERROR' /var/log/cups/error_log | tail -20
  exit 1
fi
echo "smoke test passed ($ARCH)"
