# This program reads the header of glad, the loader through which RecoilEngine reaches OpenGL,
# and prints the list of names the OpenGL layer of bar-like is built from. The makefile runs it
# on the clone's rts/lib/glad/glad.h and writes the result to build/gen/gl_names.inc.
# 01-12-2026
#
# Three kinds of lines are printed, each a call of a macro that the file which includes the
# list defines; a macro that file left undefined expands to nothing. 01-12-2026
#
#   GL_FN(Viewport)                  One line stands for every OpenGL function: glad declares a
#                                    pointer glad_glViewport for it. The name is printed without
#                                    its `gl`, because glad makes `glViewport` itself a macro.
#   GL_FLAG(ARB_sync)                One line stands for every version and extension flag, which
#                                    glad declares as GLAD_GL_ARB_sync.
#   GL_ALIAS(BindBufferARB, BindBuffer)
#                                    One line stands for every function whose name is another
#                                    function's name followed by ARB or EXT.
#
# Two functions of the old assembly programs are not printed as aliases: they share the name
# and the arguments of a function of GLSL programs and mean something else. 01-12-2026

/^GLAPI PFNGL[A-Z0-9_]+PROC glad_gl[A-Za-z0-9_]+;$/ {
    name = substr($3, 8, length($3) - 8)
    functions[++function_count] = name
    known[name] = 1
}

/^GLAPI int GLAD_GL_[A-Za-z0-9_]+;$/ {
    flags[++flag_count] = substr($3, 9, length($3) - 9)
}

END {
    print "#ifndef GL_FN\n#define GL_FN(name)\n#endif"
    print "#ifndef GL_FLAG\n#define GL_FLAG(name)\n#endif"
    print "#ifndef GL_ALIAS\n#define GL_ALIAS(name, core)\n#endif"

    for (i = 1; i <= function_count; i++)
        print "GL_FN(" functions[i] ")"
    for (i = 1; i <= flag_count; i++)
        print "GL_FLAG(" flags[i] ")"

    different["GetProgramivARB"] = 1
    different["IsProgramARB"] = 1
    for (i = 1; i <= function_count; i++) {
        core = functions[i]
        if (sub(/(ARB|EXT)$/, "", core) && (core in known) && !(functions[i] in different))
            print "GL_ALIAS(" functions[i] ", " core ")"
    }

    print "#undef GL_FN\n#undef GL_FLAG\n#undef GL_ALIAS"
}
