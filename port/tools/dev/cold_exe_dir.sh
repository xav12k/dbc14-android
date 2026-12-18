# usage: cold_exe_dir.sh <name> [toml]: copies the game exe + DLLs + config into work/dev/exe_<name> with an EMPTY cache (cold-cache / fresh-install tests)
B=/c/Dev/dbc14-pc2/port/out/build/win-amd64-release; O=/c/Dev/dbc14-pc2/work/dev/exe_$1
rm -rf "$O"; mkdir -p "$O/logs"; cp $B/dbc14.exe $B/*.dll $B/gamecontrollerdb.txt "$O/"; cp ${2:-/c/Dev/dbc14-pc2/port/dbc14_runtime.toml} "$O/dbc14.toml"; echo "$O"
