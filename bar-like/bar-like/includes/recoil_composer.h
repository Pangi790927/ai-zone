#ifndef RECOIL_COMPOSER_H
#define RECOIL_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_H
# error "recoil_composer.h uses composer types; include bar_like_composer.h first."
#endif

/**
 * @file recoil_composer.h
 * This header declares the bridge between bar-like and the engine of RecoilEngine that is
 * linked into it. bar-like stays in charge: it starts Recoil, tells it to make one step of its
 * loop at a time, reads what it needs between two steps, and stops it. The functions are
 * written in src/recoil/, which is compiled as Recoil's code is. 02-12-2026
 */

/**
 * recoil_map_t is the map that bar-like gives to RecoilEngine. Recoil keeps a map as a grid of
 * heights with edges, so it is given a rectangle of the ground: the rectangle starts at the
 * origin of the ground and runs toward growing x and z, and one unit of length of Recoil is
 * one world unit of bar-like. A rectangle that lies elsewhere on a map is given as a ground
 * whose origin lies there, a moved_ground_t. 02-12-2026
 */
struct recoil_map_t {
    /* The ground the heights are asked from. Without one, Recoil loads a map of its own kind,
    from the file its start script names. 01-12-2026 */
    vc::ref_t<ground_t> ground;

    /* How many squares of Recoil the rectangle has along x and along z. A square is 8 world
    units wide, and both counts are multiples of 128, the size of the patches Recoil cuts a
    map into. 01-12-2026 */
    int squares_x = 0;
    int squares_z = 0;

    /* The colour the scene of bar-like fills the surface of the ground with: red, green and
    blue, each from 0 to 1, written the way a screen shows it. The ground has no picture of
    itself, so Recoil and a game are given this colour wherever they ask for one, such as
    the picture of the small map. 02-12-2026 */
    float colour[3] = {0.5f, 0.5f, 0.5f};
};

/**
 * recoil_unit_state_t is what bar-like reads of one unit of RecoilEngine at one moment.
 * 01-12-2026
 */
struct recoil_unit_state_t {
    int id;             /* The number Recoil knows the unit by. */
    int team;           /* The number of the team the unit belongs to. */
    double x, y, z;     /* Where the bottom of the unit is, in world units. */
    double radius;      /* How far the unit reaches around its middle, as Recoil counts it. */
    double height;      /* How tall the unit is. */
    bool being_built;   /* True while the unit is under construction. 01-12-2026 */
    int orders;         /* How many orders wait in the unit's queue, the one it follows now
                        among them. 01-12-2026 */
};

/**
 * recoil_camera_t is the view RecoilEngine drew its world from, as OpenGL takes a view. A
 * matrix is 16 numbers, column by column. The clip space the matrices lead to is OpenGL's: x
 * grows to the right and y toward the top of the picture, and a point is inside when each of
 * x and y lies between -w and w. Its depth is nearest at 0 and farthest at w, or, when
 * `depth_symmetric` is set, nearest at -w and farthest at w. 01-12-2026
 */
struct recoil_camera_t {
    float view[16];             /* It takes a point of the world to the eye. */
    float projection[16];       /* It takes a point before the eye to the clip space. */
    float view_projection[16];  /* It is the product Recoil itself made of the two, which
                                Recoil's and the game's shaders draw with. */
    double x, y, z;             /* Where the eye stands, in world units. */
    double znear, zfar;         /* The nearest and the farthest distance that is drawn. */
    int viewport[4];            /* The part of the window the view is drawn into: its left
                                edge, its lower edge counted from the bottom of the window,
                                its width and its height, in pixels. */
    bool depth_symmetric;       /* How the depth of the clip space runs; see above. */
};

/**
 * recoil_read_camera reads the view from which RecoilEngine last drew its world, as it stood
 * at the moment Recoil asked for the ground to be drawn in its normal pass, which is the
 * view everything of that frame of Recoil is drawn from. It is called between two steps.
 * 01-12-2026
 *
 * @param view  Where the view is written; it is left as it is when there is none.
 *
 * @return 0 when the view was written, and -1 while Recoil has not drawn a world yet.
 */
int recoil_read_camera(recoil_camera_t *view);

/**
 * recoil_start makes RecoilEngine's application and lets it prepare: it reads its settings,
 * finds the games and the maps, and reads the start script named in the arguments. The match
 * itself is loaded by the first steps. 01-12-2026
 *
 * @param args  The command line Recoil receives, without the program's name.
 * @param map   The map Recoil plays on. The heights are asked from its ground once, when
 *              Recoil loads its map.
 *
 * @return 0 when Recoil is ready to be stepped and -1 otherwise.
 */
int recoil_start(const std::vector<std::string> &args, const recoil_map_t &map);

/**
 * recoil_step lets RecoilEngine make one turn of its own loop: it takes in what arrived from
 * the network, advances the simulation by the steps that are due, and runs the scripts of the
 * game. While a match loads, one call can last many seconds. 01-12-2026
 *
 * @return 1 when Recoil goes on, 0 when it has ended or was asked to end, as with Ctrl-C, and
 *         -1 when it was never started.
 */
int recoil_step();

/**
 * recoil_stop shuts RecoilEngine down. It is called once, after the last step. 01-12-2026
 *
 * @return Recoil's exit code, which is 0 when the engine ended cleanly; -1 when it was never
 *         started.
 */
int recoil_stop();

/**
 * recoil_set_setting sets one of RecoilEngine's settings for this run only: the setting takes
 * effect in the running engine, and nothing is written to Recoil's settings file. 01-12-2026
 *
 * @param key    The name of the setting, such as "snd_volmaster".
 * @param value  The value, written as text.
 *
 * @return 0 on success and -1 when Recoil is not started.
 */
int recoil_set_setting(const std::string &key, const std::string &value);

/**
 * recoil_log_watch begins to count the lines of RecoilEngine's log that hold a text. Recoil
 * and the game write there what they do, such as which parts of the game's interface they
 * load. A text that is watched already keeps its count. 02-12-2026
 *
 * @param text  The text; a line counts when it holds the text anywhere.
 */
void recoil_log_watch(const std::string &text);

/**
 * recoil_log_seen answers how many lines of RecoilEngine's log held a text since
 * recoil_log_watch was given it. 02-12-2026
 *
 * @return The count, or -1 for a text that is not watched.
 */
int recoil_log_seen(const std::string &text);

/**
 * recoil_set_fog sets where the fog of the match begins and where nothing but the fog is
 * seen, the way a script of the game sets them: each as a part of the farthest distance
 * RecoilEngine draws to, so that a number above 1 puts it beyond everything that is drawn.
 * The values hold until the game sets others. It is called between two steps, once a match
 * runs. 02-12-2026
 *
 * @param start, end  The two parts; `end` is the greater.
 *
 * @return 0 on success and -1 while no match runs.
 */
int recoil_set_fog(double start, double end);

/**
 * recoil_look_at brings the camera of the match to look at a place of the ground, at once,
 * the way a script of the game does with Spring.SetCameraTarget: the camera keeps its
 * distance from the ground and the way it looks. The place may lie beyond the rectangle
 * RecoilEngine plays on. It is called between two steps, once a match runs. 02-12-2026
 *
 * @param x, z  The place, in world units.
 *
 * @return 0 on success and -1 while no match runs.
 */
int recoil_look_at(double x, double z);

/**
 * recoil_window_resized tells RecoilEngine that the size of its window changed, the way its
 * window system would: Recoil then asks for the size again and follows it with its viewport
 * and its interface. It is called between two steps, after the OpenGL layer was told the new
 * size. 01-12-2026
 *
 * @return 0 on success and -1 when Recoil is not started.
 */
int recoil_window_resized();

/**
 * recoil_view_size reads the size of the part of its window that RecoilEngine draws the world
 * and the interface into. 01-12-2026
 *
 * @param width, height  Where the size is written, in pixels; both are 0 when Recoil is not
 *                       started.
 */
void recoil_view_size(int *width, int *height);

/**
 * recoil_frame answers how far the match is. 01-12-2026
 *
 * @return The number of steps the simulation has made, or -1 while no match runs yet.
 */
int recoil_frame();

/**
 * recoil_read_units reads the units that are alive in the match. It is called between two
 * steps. 01-12-2026
 *
 * @param units  Where the units are written; what it held before is dropped. It is left empty
 *               while no match runs.
 */
void recoil_read_units(std::vector<recoil_unit_state_t> *units);

/**
 * recoil_input_kind_e names what a device of the window of bar-like did. 01-12-2026
 */
enum recoil_input_kind_e {
    RECOIL_INPUT_KEY,           /* A key went down or up. 01-12-2026 */
    RECOIL_INPUT_KEY_SYMBOL,    /* The layout of the keyboard gives a key a character. 01-12-2026 */
    RECOIL_INPUT_TEXT,          /* The keyboard typed text. 01-12-2026 */
    RECOIL_INPUT_MOUSE_AT,      /* The mouse is at a place. 01-12-2026 */
    RECOIL_INPUT_BUTTON,        /* A button of the mouse went down or up. 01-12-2026 */
    RECOIL_INPUT_WHEEL,         /* The wheel of the mouse turned. 01-12-2026 */
    RECOIL_INPUT_FOCUS,         /* The window gained or lost the keyboard. 01-12-2026 */
    RECOIL_INPUT_MOUSE_INSIDE,  /* The mouse entered or left the window. 01-12-2026 */
    RECOIL_INPUT_CLIPBOARD,     /* The clipboard of the window system holds a text. 01-12-2026 */
};

/**
 * recoil_input_t is one thing a device of the window of bar-like did, in values that belong to
 * no window system. A kind reads only the members named for it. 01-12-2026
 */
struct recoil_input_t {
    recoil_input_kind_e kind;
    int key = 0;            /* KEY, KEY_SYMBOL: where the key lies on the keyboard, as the
                            number the USB standard gives that place on its keyboard page; 4
                            is the key that types A on an American keyboard. 01-12-2026 */
    int symbol = 0;         /* KEY_SYMBOL: the Unicode character the key types alone in the
                            layout of the keyboard, in lower case. 01-12-2026 */
    int button = 0;         /* BUTTON: 1 for the left button, 2 for the middle one, 3 for the
                            right one, 4 and 5 for the two at the side. 01-12-2026 */
    bool on = false;        /* KEY, BUTTON: it went down. FOCUS: the window has the keyboard.
                            MOUSE_INSIDE: the mouse is over the window. 01-12-2026 */
    bool repeat = false;    /* KEY: the key is held and the keyboard repeats it. 01-12-2026 */
    double x = 0;           /* MOUSE_AT: the pixels from the left edge of the window to the
                            mouse. WHEEL: the notches turned to the right. 01-12-2026 */
    double y = 0;           /* MOUSE_AT: the pixels from the upper edge of the window to the
                            mouse. WHEEL: the notches turned away from the player.
                            01-12-2026 */
    std::string text;       /* TEXT, CLIPBOARD: the text, in UTF-8. 01-12-2026 */
};

/**
 * recoil_input hands RecoilEngine one thing a device of the window did, the way Recoil's own
 * window system would: Recoil takes it in at its next step, as an event and in what it reads
 * of the state of the keyboard and the mouse. A key carries the modifier keys held at that
 * moment, a button the count of clicks, and a motion the way the mouse went. In a program
 * without Recoil's windowed flavour nothing happens. 01-12-2026
 *
 * @param event  What the device did.
 *
 * @return 0 when it was handed on, and -1 when the program has no engine in it.
 */
int recoil_input(const recoil_input_t &event);

/**
 * recoil_window_asks_t is what RecoilEngine last asked its window system to do with the mouse,
 * the cursor, the keyboard and the clipboard. 01-12-2026
 */
struct recoil_window_asks_t {
    bool cursor_shown = true;   /* The cursor is to be seen over the window. 01-12-2026 */
    bool relative = false;      /* The mouse is to be held and hidden, and only the way it
                                goes is to be told. 01-12-2026 */
    bool confined = false;      /* The mouse is to stay inside the window. 01-12-2026 */
    bool text_input = true;     /* Typed text is wanted. 01-12-2026 */
    uint32_t warps = 0;         /* How many times Recoil asked for the mouse to be put
                                somewhere since it started. 01-12-2026 */
    int warp_x = 0;             /* Where the last of those asked it to be put: the pixels
                                from the left edge of the window. 01-12-2026 */
    int warp_y = 0;             /* The pixels from the upper edge of the window. 01-12-2026 */

    /* The picture the cursor is to have, or null for the window system's own arrow: four
    bytes for every pixel, red, green, blue and alpha, row by row from the top. A picture
    never changes, so the cursor changed exactly when this pointer did. 01-12-2026 */
    std::shared_ptr<const std::vector<uint8_t>> cursor_rgba;
    int cursor_width = 0;       /* The size of the picture, in pixels. 01-12-2026 */
    int cursor_height = 0;
    int cursor_hot_x = 0;       /* The pixel of the picture that lies at the mouse's place:
                                its column from the left edge. 01-12-2026 */
    int cursor_hot_y = 0;       /* Its row from the upper edge. 01-12-2026 */

    uint32_t clipboard_puts = 0;    /* How many times Recoil put a text into the clipboard.
                                    01-12-2026 */
    std::string clipboard;          /* The last text it put there, in UTF-8. 01-12-2026 */
};

/**
 * recoil_window_asks reads what RecoilEngine last asked its window system to do, for the
 * owner of the window to do it. It is called between two steps. 01-12-2026
 *
 * @param asks  Where the wishes are written. In a program without Recoil's windowed flavour
 *              they are the ones of a window nothing was asked of.
 */
void recoil_window_asks(recoil_window_asks_t *asks);

/**
 * recoil_use_window_cursor tells RecoilEngine whether the cursor is the window system's own.
 * When it is, Recoil gives every cursor of the game to its window system as a picture and
 * draws none itself; when it is not, Recoil hides the cursor of the window system and draws
 * the cursor into its frame. Either way recoil_window_asks tells what the window is to show.
 * The choice holds for this run and is not written to Recoil's settings file. 01-12-2026
 *
 * @param wanted  True for the cursor of the window system.
 *
 * @return 0 on success and -1 when Recoil is not started.
 */
int recoil_use_window_cursor(bool wanted);

/**
 * recoil_read_selection reads which units the player has selected in the match. It is called
 * between two steps. 01-12-2026
 *
 * @param ids  Where the numbers of the selected units are written, in rising order; what it
 *             held before is dropped. It is left empty while no match runs.
 */
void recoil_read_selection(std::vector<int> *ids);

#endif
