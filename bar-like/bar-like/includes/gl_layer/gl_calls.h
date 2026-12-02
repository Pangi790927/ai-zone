#ifndef GL_CALLS_H
#define GL_CALLS_H

/**
 * @file gl_calls.h
 * This header is internal to the OpenGL layer. It declares the slot that stands behind every
 * OpenGL function pointer of glad: the slot counts the call, measures how long it takes, and
 * passes it to the answer of the layer when one was written for that function. A function
 * without an answer returns a zero value and does nothing else. While a display list is open,
 * the slot of a function that OpenGL puts into lists hands the call to the list instead.
 * 01-12-2026
 */

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <type_traits>

#include <glad/glad.h>

/* Every OpenGL function has a number, GL_ID_Viewport for glViewport, in the order of the
generated list of names. 01-12-2026 */
enum gl_call_id_t : int {
#define GL_FN(name) GL_ID_##name,
#include "gl_names.inc"
    GL_CALL_COUNT
};

/* How many times each function was called since the program started. 01-12-2026 */
extern std::atomic<uint64_t> gl_call_counts[GL_CALL_COUNT];

/* How many nanoseconds were spent inside each function since the program started: inside the
answer of the layer, counted for the outermost call when one answer calls another function of
OpenGL. 01-12-2026 */
extern std::atomic<uint64_t> gl_call_nanos[GL_CALL_COUNT];

/* How deep the calling thread is inside calls of OpenGL functions. 01-12-2026 */
extern thread_local int gl_call_depth;

/**
 * gl_call_timer_t measures one call of an OpenGL function: it lives as long as the call does
 * and adds the time to the function's sum when it is the outermost call of its thread.
 * 01-12-2026
 */
struct gl_call_timer_t {
    using clock_t = std::chrono::steady_clock;

    int id;
    clock_t::time_point begin;

    explicit gl_call_timer_t(int call_id) : id(call_id) {
        if (gl_call_depth++ == 0)
            begin = clock_t::now();
    }

    ~gl_call_timer_t() {
        if (--gl_call_depth != 0)
            return;
        const auto spent = std::chrono::duration_cast<std::chrono::nanoseconds>(
                clock_t::now() - begin);
        gl_call_nanos[id].fetch_add((uint64_t)spent.count(), std::memory_order_relaxed);
    }
};

/**
 * gl_note_thread is called for every call of an OpenGL function and remembers the calls that
 * come from a thread other than the one that loaded the layer, because the state model is not
 * guarded against two threads. 01-12-2026
 *
 * @param id  The number of the called function.
 */
void gl_note_thread(int id);

/* True while a display list is open, and true when the open list also runs the calls it takes
in, as a list opened with GL_COMPILE_AND_EXECUTE does. 01-12-2026 */
extern bool gl_list_open;
extern bool gl_list_executes;

/* Tells, by the number of a function, whether OpenGL puts a call of it into an open display
list. The other functions, such as the ones that make objects or read state, run at once.
01-12-2026 */
extern bool gl_list_takes[GL_CALL_COUNT];

/**
 * gl_list_record appends a call to the open display list. 01-12-2026
 *
 * @param call  What a later glCallList of the list runs.
 */
void gl_list_record(std::function<void()> call);

/**
 * gl_listed runs a function of the layer the way OpenGL runs a call that belongs in display
 * lists: at once when no list is open, and otherwise it is put into the open list, and run
 * too when that list was opened to run what it takes in. An answer whose OpenGL function takes
 * a pointer uses it to pass on the values behind the pointer, which OpenGL reads when the list
 * is made. 01-12-2026
 *
 * @param fn    The function; its arguments are copied into the list.
 * @param args  The arguments of this call.
 */
template <typename... args_t>
void gl_listed(void (*fn)(args_t...), std::type_identity_t<args_t>... args) {
    if (gl_list_open) {
        gl_list_record([=] { fn(args...); });
        if (!gl_list_executes)
            return;
    }
    fn(args...);
}

/**
 * gl_slot_t is the function behind one pointer of glad. `id` is the number of the OpenGL
 * function and `fn_t` is the type of its pointer, from which the arguments and the result of
 * the slot are taken. 01-12-2026
 */
template <int id, typename fn_t>
struct gl_slot_t;

template <int id, typename ret_t, typename... args_t>
struct gl_slot_t<id, ret_t (*)(args_t...)> {
    /* The answer of the layer for this function; without one the function is hollow.
    01-12-2026 */
    static inline ret_t (*answer)(args_t...) = nullptr;

    static ret_t call(args_t... args) {
        gl_call_counts[id].fetch_add(1, std::memory_order_relaxed);
        gl_note_thread(id);
        if (!answer)
            return ret_t();
        const gl_call_timer_t timer(id);
        /* A call with a pointer among its arguments cannot be kept as it is: its answer reads
        the values and hands them to gl_listed itself. 01-12-2026 */
        if constexpr (std::is_void_v<ret_t> && (!std::is_pointer_v<args_t> && ...)) {
            if (gl_list_open && gl_list_takes[id]) {
                gl_listed(answer, args...);
                return;
            }
        }
        return answer(args...);
    }

    static bool answered() {
        return answer != nullptr;
    }
};

/* GL_SLOT(Viewport) names the slot of glViewport, and GL_ANSWER(Viewport, fn) makes `fn` its
answer; the compiler refuses an answer whose arguments differ from the function's. The answer
may be written in place, as a function without a name, commas and all. 01-12-2026 */
#define GL_SLOT(name) gl_slot_t<GL_ID_##name, decltype(glad_gl##name)>
#define GL_ANSWER(name, ...) (GL_SLOT(name)::answer = (__VA_ARGS__))

/**
 * gl_fn_info_t describes one OpenGL function to the code that reports the counts. 01-12-2026
 */
struct gl_fn_info_t {
    const char *name;  /* The name of the function, such as "glViewport". 01-12-2026 */
    /* It tells whether the layer wrote an answer for the function. 01-12-2026 */
    bool (*answered)();
};

extern const gl_fn_info_t gl_fn_infos[GL_CALL_COUNT];

/**
 * gl_flag_info_t names one flag of glad: the flag of a version, such as "GL_VERSION_4_6", or
 * of an extension, such as "GL_ARB_sync". 01-12-2026
 */
struct gl_flag_info_t {
    const char *name;
    int *flag;
};

extern const gl_flag_info_t gl_flag_infos[];
extern const int gl_flag_count;

/**
 * gl_mark_loading_thread makes the calling thread the one that loaded the layer. 01-12-2026
 */
void gl_mark_loading_thread();

/**
 * gl_note_unanswered remembers a question that the model could not answer, such as a state
 * value that is not kept, so that the report of the counts can list it. 01-12-2026
 *
 * @param question  The name of the asking function, such as "glGetIntegerv".
 * @param pname     The OpenGL constant that was asked about.
 */
void gl_note_unanswered(const char *question, GLenum pname);

#endif
