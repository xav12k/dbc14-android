#!/data/data/com.termux/files/usr/bin/bash
# Adds the functions the game log reports as missing, converts again and uploads the result.
pkill -f auto_codegen; pkill -f rexglue
L=$(ls -t ~/storage/downloads/DBC14-* /sdcard/Download/DBC14-* 2>/dev/null | head -1)
G=~/dbc14/project/generated/default
C=~/dbc14/project/dbc14_config.toml
S=~/dbc14/skip.txt
echo "log: $L"
cp "$C" "$C.bak2"
grep -rhoE "loc_[0-9A-F]{8}" "$G" --include=*.cpp | cut -c5- | sort -u > "$S"
grep -rhoE "DEFINE_REX_FUNC\(sub_[0-9A-F]{8}" "$G" --include=*.cpp | grep -oE "[0-9A-F]{8}$" >> "$S"
grep -oE "^0x[0-9A-Fa-f]{8}" "$C" | cut -c3- | tr a-f A-F >> "$S"
{
  grep -oE "scan\] (candidate|lone) 0x[0-9A-F]{8}" "$L" | awk '{print substr($3,3)}' | sort -u | grep -vxFf "$S"
  grep -oE "guest address 0x[0-9A-F]{8}" "$L" | awk '{print substr($3,3)}'
  grep -oE "No function registered at [0-9A-Fa-f]{8}" "$L" | awk '{print toupper($5)}'
} | sort -u | grep -vxFf <(grep -oE "^0x[0-9A-Fa-f]{8}" "$C" | cut -c3- | tr a-f A-F) | while read h; do
  echo "0x$h = {}  # runtime-found" >> "$C"
done
echo "added now: $(grep -c runtime-found "$C")"
bash ~/dbc14/auto_codegen.sh || { echo "CODEGEN FAILED"; exit 1; }
T=$(cat ~/.dbc14/token)
cd "$G" || exit 1
git add -A
git commit -qm regen || true
git -c http.extraHeader="Authorization: Basic $(printf 'x-access-token:%s' "$T" | base64 -w0)" push -f https://github.com/xav12k/dbc14-recomp.git HEAD:generated && echo PUSHED_GEN
