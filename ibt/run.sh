#!/usr/bin/env bash
# Boot the pinned Android 17 kernel with one KernelSU module in Bochs, which emulates a processor with IBT.
# Usage: run.sh <name> <kernelsu.ko> <kernel> <ksuinit> <bochs dir> [kernel argument ...]
set -euo pipefail
name=$1 ko=$2 kernel=$3 ksuinit=$4 bochs=$5; shift 5
d=$(mkdir -p "work/$name" && cd "work/$name" && pwd)
mkdir -p "$d/root/dev" "$d/iso/boot/grub"
cp "$ksuinit" "$d/root/init"; cp "$ko" "$d/root/kernelsu.ko"; cp init.real "$d/root/init.real"
chmod 755 "$d/root/init" "$d/root/init.real"
printf 'allow_shell=1' > "$d/root/ksu_config"
(cd "$d/root" && find . | cpio -o -H newc --quiet) > "$d/iso/boot/initrd"
cp "$kernel" "$d/iso/boot/vmlinuz"
cat > "$d/iso/boot/grub/grub.cfg" <<EOF
set timeout=0
set default=0
menuentry t {
  linux /boot/vmlinuz earlyprintk=serial,ttyS0,115200,keep loglevel=8 panic=0 $*
  initrd /boot/initrd
}
EOF
grub-mkrescue -o "$d/boot.iso" "$d/iso" >/dev/null 2>&1
cat > "$d/bochsrc" <<EOF
megs: 2048
cpu: model=tigerlake, count=1, ips=200000000, reset_on_triple_fault=0, ignore_bad_msrs=1
romimage: file=$bochs/share/bochs/BIOS-bochs-latest
vgaromimage: file=$bochs/share/bochs/VGABIOS-lgpl-latest.bin
ata0-master: type=cdrom, path=$d/boot.iso, status=inserted
boot: cdrom
com1: enabled=1, mode=file, dev=$d/serial.txt
display_library: nogui
log: $d/bochs.log
panic: action=fatal
error: action=report
info: action=ignore
clock: sync=none, time0=1
EOF
"$bochs/bin/bochs" -q -f "$d/bochsrc" > "$d/stdout.txt" 2>&1 &
pid=$!
for ((s = 0; s < ${LIMIT:-1200}; s += 5)); do
  sleep 5
  if grep -qaE 'IBTTEST: finished|Kernel panic - not syncing' "$d/serial.txt" 2>/dev/null; then sleep 20; break; fi
  kill -0 $pid 2>/dev/null || break
done
kill $pid 2>/dev/null || true
echo "after ${s}s" > "$d/result.txt"
grep -aE 'Linux version|Command line|CET detected|Using (kCFI|FineIBT)|Disabling CFI|KernelSU|Missing ENDBR|kernel BUG|RIP: 0010|Kernel panic|IBTTEST' "$d/serial.txt" >> "$d/result.txt" || true
