# This script turns all the cores back on

for x in /sys/devices/system/cpu/cpu[0-7]*/online; do
  echo 1 > "$x" 
  echo "Core $x on"
done