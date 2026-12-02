# This program reads the lists of files that object files were compiled from, as the compiler
# writes them, and prints an object file, a tab and a copy for every file of RecoilEngine in
# such a list that recoil/ holds a copy of. built_from_originals.sh runs it and says what the
# pairs are for. `copies` is the directory recoil/, `rts` is the directory of Recoil's code in
# the clone, and the environment variable BL_COPIES holds the paths of the copies, one to a
# line. 02-12-2026

BEGIN {
    count = split(ENVIRON["BL_COPIES"], path, "\n")
    for (i = 1; i <= count; i++)
        copy_of[rts substr(path[i], length(copies) + 1)] = path[i]
}

# A list is named after its object file: Recoil's build adds `.d` to the name of the object
# file, and the makefile of bar-like puts `.d` in the place of `.o`. 02-12-2026
FNR == 1 {
    object = FILENAME
    if (!sub(/\.o\.d$/, ".o", object))
        sub(/\.d$/, ".o", object)
}

# The compiler writes a path the way it built it, so a header that was reached through `..`
# keeps the `..` in its path. It is taken out here before the path is looked up. 02-12-2026
{
    for (i = 1; i <= NF; i++) {
        word = $i
        while (index(word, "/../") && sub(/\/[^\/]+\/\.\.\//, "/", word))
            ;
        if (word in copy_of)
            print object "\t" copy_of[word]
    }
}
