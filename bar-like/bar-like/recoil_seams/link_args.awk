# This program filters the words of the link command that RecoilEngine's build wrote, one word
# to a line, for link_args.sh, which explains the changes. `d` is the directory the paths in
# that command are counted from, and `flavour` is `headless` or `legacy`. 01-12-2026

/\/System\/Main\.cpp\.o$/       { next }
/\/Linux\/MessageBox\.cpp\.o$/  { next }
/\/liblua\.a$/                  { next }
/\/libluasocket\.a$/            { next }
/\/libno-sound\.a$/             { print d "/../../System/Sound/libsound.a"; next }
flavour == "legacy" && (/\/libglad\.a$/ || /\/libGL\.so$/ || /\/libSDL2[^\/]*\.so$/) { next }
/\.o$/ || /\.a$/                { print d "/" $0; next }
/^\/.*\.so$/ || /^-l/           { print; next }
/^-Wl,-(no-)?whole-archive$/    { print; next }
