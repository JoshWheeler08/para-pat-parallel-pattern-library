# This script turns off the cores from 0 to $1

echo "Cores to turn off : $1";

for x in /sys/devices/system/cpu/cpu[0-"$1"]*/online; do
  echo 0 >"$x"
  echo "Core $x off"
done