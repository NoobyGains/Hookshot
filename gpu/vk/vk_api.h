/* The Vulkan back end (hookshot_vk.dll, hookshot_vk.so on Linux) and the game executable: what each gives the other.

   The executable records the game's NVN command buffers (host/nvn_native.c) and calls a renderer through the rx_*
   functions (gpu/render/rx_nvn.h). Unless RX_BACKEND names another, host/rx_backend.c loads it, hands it the host
   functions below and routes the rx_* calls to the table it returns; otherwise they go to the WebGPU renderer in
   the executable. The DLL carries Eden's shader recompiler (gpu/vk/eden, SPIR-V back end) and sirit: their C++
   namespaces are the same as those of the WebGPU renderer's suyu copy, so the two live in different binaries. */
#pragma once

#include <stdint.h>

#include "../render/rx_nvn.h"   /* (the NVN objects and command records: C) */

#ifdef __cplusplus
extern "C" {
#endif

#define MKWVK_API_VERSION 29   /* (29: HOS_COUNTERS, host_counters; 28: MkwVkHost.take_text, the Insert menu's text fields; 27: main's Mods page (mod, mod_shared, mods_save, MkwVkMod: 23 on main) joined with the input batch's 23-26; 26: the NFC tags, nfc_count to nfc_scan_name; 25: MkwVkHost.rumble_test; 24: HOS_KEY_SPRINT, a control past the Switch's buttons with gamepad inputs: binding and bind take them) */
enum { HOS_OPT_CHEAT_HEARTS = 32, HOS_OPT_CHEAT_FLIGHT, HOS_OPT_CHEAT_ACTION, HOS_OPT_CHEAT_CAMERA, HOS_OPT_CHEAT_SPEED };
/* (hookshot) the Gameplay tab's Text size (host/oot_text_size.c): 0 the game's, 1 110%, 2 125%, 3 150%, 4 175% */
enum { HOS_OPT_TEXT_SIZE = 10 };
/* (hookshot) the Motion page's rows (host/pad_sdl.c reads them, vk_replay.cpp's option answers them): Motion controls on
   or off, the horizontal's and the vertical's sensitivity in percent, each turned around, and the deadzone (0 to 2) */
enum { HOS_OPT_GYRO = 18, HOS_OPT_GYRO_SENS_X, HOS_OPT_GYRO_INV_X, HOS_OPT_GYRO_INV_Y, HOS_OPT_GYRO_SENS_Y, HOS_OPT_GYRO_DEADZONE };
/* (hookshot) NVIDIA DLSS's camera jitter (host/rx_backend.c, gpu/vk/vk_dlss.cpp): the scene's width and height while DLSS
   draws, 0 when there is to be no jitter, and the jitter sequence's length. 24 on: 18 to 23 are the motion rows' */
enum { HOS_OPT_DLSS_JITTER_W = 24, HOS_OPT_DLSS_JITTER_H, HOS_OPT_DLSS_JITTER_PHASES };
/* (hookshot) the Audio tab's rows (host/nn_audio.c reads them every 100 ms): the volume in percent, and no sound while
   another window has the focus */
enum { HOS_OPT_VOLUME = 27, HOS_OPT_MUTE_BACKGROUND };
/* (hookshot) the Controls tab's Walk mode and Walk speed (host/nn_hid.c: the Walk control, HOS_KEY_WALK; 85 and 86 here: 49 and 50, reserved for Walk below, are left to upstream's own): 0 Link walks
   while its key is held, 1 one press walks and the next runs again; how far the movement keys then tilt the left stick, in
   percent of the way (15 to 90) */
enum { HOS_OPT_WALK_MODE = 85, HOS_OPT_WALK_SPEED };
/* (hookshot) the Insert menu's HDR set to Native (host/nn_vi.c QueryDisplayHdrStatus and QueryDisplayHdrPaperWhite): whether
   the game is told its display is HDR10 (the swapchain is one), and the peak and paper white it is told, in nits */
/* (HOS_OPT_DISCORD, 43: the Insert menu's Discord status row, host/discord_rpc.c: 1 on; HOS_OPT_SKIP_TITLE, 44: its Skip
   title screen row, host/oot_autoload.c: 1 on) */
enum { HOS_OPT_HDR_NATIVE = 40, HOS_OPT_HDR_PEAK, HOS_OPT_HDR_WHITE, HOS_OPT_DISCORD, HOS_OPT_SKIP_TITLE };
/* (HOS_OPT_DISABLE_CAMERA_CENTERING, 45: Controls' movement-follow yaw, host/mouse_native.c: 0 stock, 1 disabled) */
enum { HOS_OPT_DISABLE_CAMERA_CENTERING = 45 };
/* (hookshot) the Insert menu's Camera speed: the right stick's camera turn in percent of the game's, 50 to 400 (host/nn_vi.c
   hos_camera_scale, nx2/oot_patches.py). 48: after the HDR and Discord rows' 40 to 43, Skip title's 44 and camera centering's 45 */
enum { HOS_OPT_CAMERA_SPEED = 48 };
/* (HOS_OPT_PROMPTS, 46: the Button prompts row, host/prompts.c: 0 Auto, else HOS_PROMPT_* + 1; a change shows at once) */
enum { HOS_OPT_PROMPTS = 46 };
/* (HOS_OPT_HDR_TONEMAP, 47: HDR set to Native with its Tone mapper row on PsychoV35, vk_menu.cpp scene_tonemap_on; host/nn_vi.c
   makes the scene buffer RGBA16F only then, so Native HDR with the row on Vanilla keeps the game's R11G11B10F and the
   temporal upscalers, which take only that scene) */
enum { HOS_OPT_HDR_TONEMAP = 47 };
/* Gameplay's vertical field of view, percent of the game's current angle; 100 is unchanged. */
/* 49 and 50 are reserved for Walk mode and Walk speed (#2345). */
enum { HOS_OPT_FOV = 51 };
/* (HOS_OPT_KEYBOARD, 87: the Controls tab's Keyboard row, host/nn_hid.c keyboard_counts: 0 Auto (the keys count only while no
   controller is connected), 1 On, 2 Off. Longshot has it at 54, which is hold-to-toggle's here) */
enum { HOS_OPT_KEYBOARD = 87 };
/* (HOS_OPT_SKIP_OPENING, 52: Gameplay's Skip opening, host/hos_main.c hos_oot_opening. Off. The new-game story movie
   and Navi waking Link. 44 stays reserved for Skip title, 49 and 50 for Walk, 60 for the item wheel. A new option id
   answered by the existing option callback does not change MkwVkHost or MkwVkRenderer.) */
enum { HOS_OPT_SKIP_OPENING = 52 };
/* The Auto run row (Controls): 0 Off, 1 On, A (the sprint) kept held after it is let go (host/auto_run.h,
   host/nn_hid.c). */
enum { HOS_OPT_AUTO_RUN = 55 };
/* (HOS_OPT_FPS_CAP, 53: the Game frame rate cap row, host/nn_vi.c fps_refresh reads it at each present: 0 the console's 60, then
   90, 120, 144, 165, 240, 6 Uncapped; a change applies in play) */
enum { HOS_OPT_FPS_CAP = 53 };
/* (HOS_OPT_HOLD_TOGGLE, 54: the Controls page's Toggle column, host/nn_hid.c: the Switch buttons held by one press and let go by
   the next, 1 << HOS_SW_* (never Plus or Minus); 0, none, by default. Longshot has it at 54 too) */
enum { HOS_OPT_HOLD_TOGGLE = 54 };
/* (HOS_OPT_DAMAGE_TAKEN, 56: Damage taken, 0 Half, 1 Normal (unchanged), 2 Double, 3 Quadruple; Longshot has it at 55, which
   the Auto run row has here) */
enum { HOS_OPT_DAMAGE_TAKEN = 56 };
/* (HOS_OPT_VIEW_DISTANCE, 57; HOS_OPT_GRASS, 58; HOS_OPT_SHADOW_DISTANCE, 59: the Graphics tab's rows host/oot_view.c reads
   once a frame, live. Steps: View 0 Short, 1 Original, 2 Far, 3 Very far, 4 Max; Grass 0 Off, 1 Less, 2 Original, 3 More,
   4 Dense; Shadows 0 Short, 1 Original, 2 Far, 3 Max) */
enum { HOS_OPT_VIEW_DISTANCE = 57, HOS_OPT_GRASS, HOS_OPT_SHADOW_DISTANCE };
/* (HOS_OPT_CONTACT_SHADOWS, 91: the Graphics tab's Contact shadows, 1 On (the game's), 0 Off; HOS_OPT_BASE_QUALITY, 92: its Base
   quality, 0 Normal (the game's), 1 Low, the game's own handheld preset. Both host/oot_view.c, live. Longshot PR #227 has them at
   67 and 68; 91 to 93 are this tree's for the menu batch, and 93 is kept for Object detail, which that pull request also has) */
enum { HOS_OPT_CONTACT_SHADOWS = 91, HOS_OPT_BASE_QUALITY };
/* (HOS_OPT_CLASSIC_COUNTERS, 61: the Gameplay tab's Classic counters, host/oot_counters.c: 0 Off, 1 On; live. 60 is kept
   for the Item wheel: tests/test_option_ids.py) */
enum { HOS_OPT_CLASSIC_COUNTERS = 61 };
/* (HOS_OPT_HERO_MODE, 62: the Gameplay tab's Hero mode, 0 Off, 1 On; live: host/oot_damage.c doubles the damage Link takes and
   host/oot_hero.c takes the recovery hearts out of the drop lotteries' results, nx2/oot_patches.py patch_drops) */
enum { HOS_OPT_HERO_MODE = 62 };
/* (HOS_OPT_AUDIO_OUTPUT, 63: the Audio output row, 0 Auto, 1 Stereo, 2 5.1, 3 Mono; host/nn_audio.c averages the final stereo
   output live on Mono only. Longshot has it at 57, which View distance has here) */
enum { HOS_OPT_AUDIO_OUTPUT = 63 };
/* (HOS_OPT_NAVI_CALLOUTS, 64: the Gameplay tab's Navi callouts, 1 On (the game's), 0 Off; host/oot_navi.c, nx2/oot_patches.py
   patch_navi_hints: Off, no area hint is registered with Navi, from the next one the game would register. 63 is the Longshot
   port's Audio output, 54 its Hold toggle) */
enum { HOS_OPT_NAVI_CALLOUTS = 64 };
/* (HOS_OPT_SPRINT, 87 is Keyboard's; 88: the Controls tab's Sprint row, host/nn_hid.c sprint_step: 1 on, 0 Sprint's key and button do
   nothing. Longshot has it at 54, which is hold-to-toggle's here) */
enum { HOS_OPT_SPRINT = 88 };
/* (HOS_OPT_TELEPORT_PICTURES, 94: whether the Teleport page's screenshots are taken, gpu/vk/vk_menu.cpp; only while the Debug
   tools are on. host/hos_main.c oot_capture_tick watches for Link settling in a map only then. NotRexed has it at 59, which
   Shadow distance has here.) */
enum { HOS_OPT_TELEPORT_PICTURES = 94 };

/* (hookshot) the controls' names (host/nn_hid.c, host/pad_sdl.c, the pad_ and key_ lines of hookshot_options.ini):
   the Switch's buttons in nn::hid's bit order, and a gamepad's inputs by position (the bottom face button first:
   A on an Xbox pad, cross on a DualSense). Keep the saved position values when adding inputs. */
enum { HOS_SW_A, HOS_SW_B, HOS_SW_X, HOS_SW_Y, HOS_SW_LS, HOS_SW_RS, HOS_SW_L, HOS_SW_R, HOS_SW_ZL, HOS_SW_ZR,
       HOS_SW_PLUS, HOS_SW_MINUS, HOS_SW_LEFT, HOS_SW_UP, HOS_SW_RIGHT, HOS_SW_DOWN, HOS_SW_N };
enum { HOS_PAD_SOUTH, HOS_PAD_EAST, HOS_PAD_WEST, HOS_PAD_NORTH, HOS_PAD_BACK, HOS_PAD_GUIDE, HOS_PAD_START,
       HOS_PAD_LSTICK, HOS_PAD_RSTICK, HOS_PAD_LSHOULDER, HOS_PAD_RSHOULDER, HOS_PAD_UP, HOS_PAD_DOWN, HOS_PAD_LEFT,
       HOS_PAD_RIGHT, HOS_PAD_LTRIGGER, HOS_PAD_RTRIGGER, HOS_PAD_RPADDLE1, HOS_PAD_LPADDLE1,
       HOS_PAD_RPADDLE2, HOS_PAD_LPADDLE2, HOS_PAD_TOUCHPAD, HOS_PAD_N };
/* (hookshot) the inputs that have prompt artwork (host/prompts.c, nx2/prompt_assets.py's PADS): the prompt font's code
   points go by this count, so the paddles and the touchpad past it show their Switch button's default icon. HOS_PAD_TOUCHPAD:
   a DualShock 4's or DualSense's touchpad click; while no row of the Controls page takes it, it opens the Insert menu as F1
   does (gpu/vk/vk_menu.cpp) */
enum { HOS_PAD_ART_N = HOS_PAD_RTRIGGER + 1 };
enum { HOS_BIND_PAD, HOS_BIND_KEY };
/* (hookshot) the controller faces of the button prompts (host/prompts.c): the Switch, then nx2/prompt_faces.py FACES' order,
   then the keyboard's (nx2/prompt_keys.py: the keys bound, not the pad inputs); the Button prompts row's value is one more (0
   Auto) */
enum { HOS_PROMPT_SWITCH, HOS_PROMPT_XBOX, HOS_PROMPT_PS4, HOS_PROMPT_PS5, HOS_PROMPT_STEAMDECK, HOS_PROMPT_KEYBOARD, HOS_PROMPT_N };
/* (hookshot) what of the button prompts follows a new face or new controls at once (MkwVkHost.prompts_live, a bit each):
   the textures (the ocarina's notes, the Talk ring's letters, the System page's controller), the layouts (the Talk ring's
   places, the ocarina hint's spacing), the icons in texts; the rest at the next start */
enum { HOS_PROMPTS_LIVE_TEXTURES = 1, HOS_PROMPTS_LIVE_LAYOUTS = 2, HOS_PROMPTS_LIVE_TEXTS = 4, HOS_PROMPTS_LIVE_ALL = 7 };
/* keys only (HOS_BIND_KEY), after the Switch's buttons: the left stick's and the camera's directions, and Walk (while its
   key is held, the movement keys tilt the left stick less: host/nn_hid.c walk_held). The ocarina's five note controls
   take a gamepad input too, and share it: a note's key can be some other control's key at once, host/nn_hid.c has_pad;
   then Sprint, keys and gamepad inputs, which holds A while Link is steered (host/nn_hid.c: the game's run on A held) */
enum { HOS_KEY_MOVE_UP = HOS_SW_N, HOS_KEY_MOVE_DOWN, HOS_KEY_MOVE_LEFT, HOS_KEY_MOVE_RIGHT, HOS_KEY_CAM_UP,
       HOS_KEY_CAM_DOWN, HOS_KEY_CAM_LEFT, HOS_KEY_CAM_RIGHT, HOS_KEY_OC_NOTE_L, HOS_KEY_OC_NOTE_R,
       HOS_KEY_OC_NOTE_A, HOS_KEY_OC_NOTE_Y, HOS_KEY_OC_NOTE_X, HOS_KEY_WALK, HOS_KEY_SPRINT, HOS_KEY_N };

/* (hookshot) the mouse over the window while it is free (not captured): the Insert menu's (host/display.c,
   host/posix/display_sdl.c). x and y: the cursor in the window's pixels, of a window width x height pixels (the
   swapchain's, as a rule); held: the buttons down now, pressed: those pressed since the last read (1 left, 2 right,
   4 middle); wheel: the wheel's notches since then, away from the player positive */
enum { HOS_MOUSE_LEFT = 1, HOS_MOUSE_RIGHT = 2, HOS_MOUSE_MIDDLE = 4 };
typedef struct MkwVkPointer {
    int32_t x, y, width, height;
    uint32_t held, pressed;
    int32_t wheel;
} MkwVkPointer;

/* (hookshot) one of the Insert menu's settings, for the control bridge (MkwVkRenderer setting): key is its line in
   hookshot_options.ini, name the row's, text how the menu shows the value */
typedef struct MkwVkSetting {
    char key[32], name[48], text[64], tab[16];
    int value, lo, hi, step;
    int restart, fixed;   /* the change applies at the next start; nothing to choose on this PC (the menu shows it greyed) */
} MkwVkSetting;

/* (version 27, hookshot; 23 on main) a mod in the game's mods folder (host/mods.c), for the Insert menu's Mods page (Gameplay, Mods) */
typedef struct MkwVkMod {
    char name[260];     /* its folder in the mods folder, '/' between folders (UTF-8): its line in mods/hookshot-mods.ini */
    int32_t on;         /* loaded in this run */
    int32_t files;      /* its RomFS files */
    int32_t renamed;    /* off by its folder's name ('-' or '_' first, its own or a folder's it is in): not the menu's to turn on */
    int32_t exefs;      /* it has an exefs folder (left out: the game's code is compiled ahead of time) */
} MkwVkMod;
/* (hookshot, version 28) typed text for the Insert menu's text fields (MkwVkHost.take_text, host/rx_backend.c): a character
   comes as its Unicode code point, an editing key as HOS_TEXT_KEY | its Windows key code (VK_LEFT, VK_RIGHT, VK_HOME, VK_END,
   VK_BACK, VK_DELETE, VK_RETURN, VK_ESCAPE). The focus take_text is given: none, a field has the keyboard, or that and a paste
   asked (the clipboard's first line comes as typed) */
enum { HOS_TEXT_KEY = 0x40000000 };
enum { HOS_TEXT_OFF, HOS_TEXT_ON, HOS_TEXT_PASTE };

/* what the executable gives the back end */
typedef struct MkwVkHost {
    uint32_t version;   /* MKWVK_API_VERSION */
    void (*log)(const char *line);
    /* guest memory: the window, and GPU addresses (pools, below 1 TB the guest address itself) */
    uint8_t *(*guest_base)(void);
    uint64_t (*guest_size)(void);
    uint8_t *(*gpu_ptr)(uint64_t gpu, uint64_t *avail);
    uint64_t (*gpu_guest)(uint64_t gpu);
    int (*gpu_read)(uint64_t gpu, void *dst, uint64_t n);
    int (*gpu_write)(uint64_t gpu, const void *src, uint64_t n);
    /* guest pages written since the last call (the soft write watch): count, page numbers in *pages (freed with
       free_pages) */
    int64_t (*collect_written)(uint32_t **pages);
    void (*free_pages)(uint32_t *pages);
    void (*mark_written)(const void *p, uint64_t n);
    /* clocks: the guest tick (31.25 MHz from the start), host ns */
    uint64_t (*ticks)(void);
    int64_t (*now_ns)(void);
    /* NVN texture layouts (nvn_tex.c) */
    void (*tex_layout)(const nvn_texdesc *d, nvn_texlayout *o);
    uint64_t (*tex_level_offset)(const nvn_texdesc *d, unsigned level);
    int (*fmt_bpb)(int format, int *bw, int *bh);
    void (*tex_level_tiles)(const nvn_texdesc *d, unsigned level, unsigned *tile_h, unsigned *tile_d);
    uint32_t (*tex_linear_stride)(const nvn_texdesc *d);
    int (*depth_minus_w)(void);
    /* the memory pools ({guest start, size} each; returns the count, at most max) and a number that changes with
       them (host/nvdrv.c) */
    int (*gpu_pools)(uint64_t (*out)[2], int max);
    uint32_t (*maps_generation)(void);
    /* a number that changes with every mapping of NVN's virtual pools' pages (MapVirtual: sparse textures) */
    uint32_t (*vmap_generation)(void);
    /* the logical processors kept from the game's threads, for the replay thread (0: none) */
    uint64_t (*reserved_cpus)(void);
    /// The soft write watch's marks within [ranges[i][0], ranges[i][1]) only, read and cleared (free with free_pages)
    int64_t (*collect_written_in)(const uint64_t (*ranges)[2], int n, uint32_t **pages);
    /// Zeroed guest memory of the renderer's own (address space above the heap, never freed; 0 when none is left):
    /// what the NVN driver keeps in GPU memory of its own, such as its constant banks
    uint64_t (*guest_alloc)(uint64_t size);
    /// (debugging) CPU writes to [guest, guest + size) logged with the writer's guest call stack (a page watch)
    void (*watch_guest_writes)(uint64_t guest, uint64_t size);
    /* (hookshot) the gamepads' inputs held now (1 << HOS_PAD_*), whatever they are bound to: the Insert menu's
       (host/nn_hid.c) */
    uint32_t (*pad_raw)(void);
    /* (hookshot) the controls, for the Insert menu's Controls page. button: the Switch's, HOS_SW_*; set HOS_BIND_PAD:
       the gamepad inputs that press it (HOS_PAD_* positions, -1 none; slots 0 and 1); set HOS_BIND_KEY: the keys that
       do (Windows key codes, 0 none; slots 0 and 1; a mouse button's too, and HOS_KEY_* past the Switch's buttons).
       bind with button -1: all back to their defaults.
       (version 19: HOS_BIND_PAD takes the ocarina's note rows too, HOS_KEY_OC_NOTE_*, which start unset;
       version 24: and Sprint, HOS_KEY_SPRINT, a key and a gamepad input of its own) */
    int (*binding)(int set, int button, int slot);
    void (*bind)(int set, int button, int slot, int code);
    /// Display aspect of the presented picture, after crop: the camera aspect applied at startup.
    /// Zero means no override; the renderer then fits the cropped texture's pixel aspect.
    float (*aspect_ratio)(void);
    int (*take_key_press)(int key);
    /* (hookshot) the free mouse (MkwVkPointer), read and its presses and wheel cleared: 1 when the cursor is over the
       window and the window has the focus. The Insert menu releases the mouse while it is open: WM_APP + 8 to the
       window, wParam 1 open, 0 closed (the capture it had then comes back) */
    int (*pointer)(MkwVkPointer *out);
    /* (hookshot) the microphones for the game's input streams (host/nn_audio_in.c), for the Insert menu's Microphone row:
       how many there are (listing them again), one's name, and the row's choice: mode 0 off, 1 the system's default, 2 the
       microphone of that name (index: its place in the list, -1 while it is not plugged in) */
    int (*mic_count)(void);
    const char *(*mic_name)(int index);
    void (*mic_select)(int mode, const char *name, int index);
    /* (hookshot) the controllers' motion sensors, for the Insert menu's Motion controls row (host/pad_sdl.c): 0 no
       controller, 1 controllers with no gyroscope, 2 one with a gyroscope */
    int (*gyro_status)(void);
    /* (hookshot) the log lines queued so far written out now (host/hos_thread.c log_queue): before the back end ends
       the process itself (replay_fatal), so a device lost's report is not lost with it */
    void (*log_flush)(void);
    /* (hookshot) the controller face of the button prompts the game was given at its start (host/prompts.c): HOS_PROMPT_*;
       -1 none (the game's own icons), or not chosen yet */
    int (*prompt_face)(void);
    /* (hookshot) the game's romfs folder (--romfs, or romfs beside the executable): the overlays read the game's own menu font
       from it (gpu/vk/vk_imgui.cpp), in memory only */
    const char *(*romfs_dir)(void);
    /* (hookshot) ultrawide's menus (nx2/oot_wide.py KEEP_VTABLES): keep_mask sets which of those screens keep the whole picture
       (a bit each; HOS_WIDE_KEEP=<hex> over it); returns the margin of the middle 16:9 at either side, a fraction of the
       picture's width (0: the picture is 16:9) */
    float (*wide_menus)(uint32_t keep_mask);
    /* (version 15, hookshot) the FPS counter's Breakdown (gpu/vk/vk_fps.cpp): time asleep so far, in ns (host/hos_thread.c):
       [0] OoT's present poll, waiting for its frame's GPU work; [1] the window's acquire pacing the frames (both whichever
       thread they are on), and the calling thread's other guest sleeps. Asked by the thread that presents, at its present */
    void (*slept_ns)(int64_t out[2]);
    /* (version 15, hookshot) whether the host times those sleeps: 1 while the Breakdown shows, 0 (the default) costs nothing */
    void (*fps_timing)(int on);
    /* (version 17, hookshot) what of the button prompts a change of face or controls reaches at once (host/prompts.c):
       HOS_PROMPTS_LIVE_* bits; 0 none (a mod's files, built without the prompts, or not loaded yet) */
    int (*prompts_live)(void);
    /* (version 20, hookshot) the main screen's size in pixels, as host/hos_main.c takes its shape at the start (Windows: the
       primary's; Linux: SDL's primary desktop), for the Insert menu's Aspect ratio and Output resolution rows: 0 when not known */
    int (*screen_size)(int *width, int *height);
    /* (version 22, hookshot) ultrawide: how far the loading cover between two areas is closed, 0 (not shown) to 1 (black),
       while the game draws it in the middle 16:9 with the menus (wide_menus's keep_mask) and so leaves the sides open
       (host/hos_main.c hos_wide_cover); 0 when it covers the whole picture itself. Asked at each present */
    float (*wide_cover)(void);
    /* (version 27, hookshot; 23 on main) the mods (host/mods.c), for the Insert menu's Mods page: the index-th (MkwVkMod) in this run's
       load order (a later mod wins a file both have), those off by their folder's name last; 1, or 0 past the last */
    int (*mod)(int index, MkwVkMod *out);
    /* how many RomFS files the a-th and the b-th mods both have, on or off (the Mods page's conflicts, for any choice) */
    int (*mod_shared)(int a, int b);
    /* the mods for the next start, kept in mods/hookshot-mods.ini: order holds the index of every mod not off by its folder's
       name, each once, in the load order wanted (order[0] loads first); on[i] whether order[i] loads. 1 written, 0 not (the
       file as it was) */
    int (*mods_save)(const int *order, const int *on, int n);
    /* (version 23, hookshot) shared keyboard acceptance policy; mouse buttons remain independent. */
    int (*keyboard_counts)(int key);
    /* (version 25, hookshot) a short rumble on the controllers at the Rumble strength as it is now: the Insert menu's row plays it when
       it is changed (host/pad_sdl.c) */
    void (*rumble_test)(void);
    /* (version 26, hookshot) the NFC tags of the player's folder (host/nn_nfp.c), for the Insert menu's NFC tab: how many there
       are (listing them again), one's name (its file's, without the ending), one held to the reader (index; -1: taken away;
       returns 0 when its file is not an NFC tag's), and what the reader is doing (bits: 1 the game uses NFC tags, 2 it waits for
       one now, 4 one is held to it, 8 the game has read it), and the folder */
    int (*nfc_count)(void);
    const char *(*nfc_name)(int index);
    int (*nfc_tap)(int index);
    int (*nfc_state)(void);
    const char *(*nfc_dir)(void);
    /* (version 26) a tag on the Switch 2 Pro Controller's reader copied into that folder (host/nn_nfp.c, host/pad_switch2.c):
       start 1 begins a scan; returns 0 none, 1 looking for a tag, 2 saved (nfc_scan_name: its file's name), 3 no tag in ten
       seconds, 4 the tag is not a figure's, 5 no such controller over USB, 6 it could not be read or written */
    int (*nfc_scan)(int start);
    const char *(*nfc_scan_name)(void);
    /* (version 28, hookshot) the Insert menu's text fields.
       focus HOS_TEXT_OFF while none has the keyboard (the window takes no text then: no input method opens over the game,
       and what was queued is dropped), HOS_TEXT_ON while one has it,
       HOS_TEXT_PASTE to paste the clipboard's first line into it; then what was typed since the last call into out, at most
       max, in order (characters and HOS_TEXT_KEY editing keys, repeats included; Ctrl+V and Shift+Insert paste): the count.
       host/display.c (WM_CHAR, WM_KEYDOWN) and host/posix/display_sdl.c (SDL's text input and key events) put them in */
    int (*take_text)(int focus, uint32_t *out, int max);
    /* (version 29, hookshot) HOS_COUNTERS (gpu/vk/vk_replay.cpp counters_tick): the runtime's counters for a line, as JSON
       members without braces ("heap_mb":...,"private_mb":...), written into out (cap bytes); their length, 0 for none */
    int (*host_counters)(char *out, int cap);
} MkwVkHost;

/* One completed temporal-upscale sample; all zero while inactive. */
typedef struct MkwVkJitter {
    uint32_t width, height, phases;
} MkwVkJitter;

/* what the back end gives the executable: the rx_* functions (gpu/render/rx_nvn.h, rx_core) */
typedef struct MkwVkRenderer {
    uint32_t version;
    int (*start)(void *hwnd);
    void (*resize)(int width, int height);
    const char *(*describe)(void);
    void (*stats)(int64_t *draws, int64_t *skipped, int64_t *pipelines);
    void (*nvn_submit)(const uint64_t *handles, int n);
    uint64_t (*nvn_fence)(void);
    uint64_t (*nvn_pushed)(void);
    uint64_t (*nvn_replayed)(void);
    int (*nvn_wait)(uint64_t fence, uint64_t timeout_ns);
    void (*wait_writebacks_reading)(const void *p, uint64_t n);
    void (*nvn_finish)(void);
    void (*nvn_present)(const nvn_tex *t, const int crop[4]);
    void (*nvn_register_texture)(int id, const nvn_tex *t, const nvn_view *v);
    void (*nvn_register_sampler)(int id, const nvn_samp_par *p);
    void (*nvn_set_texture_pool_size)(int n);
    void (*nvn_texture_released)(const nvn_tex *t);
    void (*nvn_program_released)(const nvn_prog *p);
    void (*nvn_read_texels)(const nvn_tex *t, unsigned level, unsigned layer0, const NVNcopyRegion *r, uint8_t *dst,
                            uint64_t row_pitch, uint64_t image_pitch);
    void (*nvn_write_texels)(const nvn_tex *t, unsigned level, unsigned layer0, const NVNcopyRegion *r,
                             const uint8_t *src, uint64_t row_pitch, uint64_t image_pitch);
    void (*nvn_invalidate)(uint64_t gpu, uint64_t size);
    void (*nvn_pool_created)(uint64_t gpu, uint64_t size);   /* a memory pool made (non-virtual): imported early */
    /* whether the GPU may use guest memory in [lo, hi) through an import (the host keeps such pages committed) */
    int (*guest_imported)(uint64_t lo, uint64_t hi);
    /* virtual pages [gpu, gpu + size) mapped now are about to be unmapped or remapped (the old mapping still in place):
       what the GPU wrote into textures there goes into their memory first */
    void (*nvn_vmap_changing)(uint64_t gpu, uint64_t size);
    /* a texture initialized (its storage: whether the CPU's reads of a range may need a texture's texels) */
    void (*nvn_texture_created)(const nvn_tex *t);
    /* the CPU set an event's value: in order with the submits (the GPU's waits on it) */
    void (*nvn_event_signal)(uint64_t gpu, uint32_t value);
    int (*option)(int id);   /* (hookshot, the Insert menu) 0: game time follows the clock, 1: the menu is open, 2: dynamic resolution, 3: its fixed scale in percent, 4: the controllers count behind other windows, 5: text speed (0 normal to 3 instant), 6: Mouse camera (host/mouse_native.c; 1 native mouse look, 2 off: the mouse is never captured),
                                7: the mouse's sensitivity in percent, 8: its up and down swapped (host/nn_hid.c),
                                18 to 23: the Motion page (HOS_OPT_GYRO*: motion controls from a pad's gyroscope, host/pad_sdl.c;
                                the horizontal and vertical sensitivity in percent, each turned around, the deadzone),
                                27: the volume in percent, 28: no sound while another window has the focus (host/nn_audio.c),
                                48: the camera's turn speed in percent of the game's (host/nn_vi.c) */
    /* a submit with its queue */
    void (*nvn_submit_q)(const uint64_t *handles, int n, uint64_t queue);
    /* (hookshot) a fence of one queue: the value its own last submission signals (nvnQueueFenceSync) */
    uint64_t (*nvn_fence_q)(uint64_t queue);
    /* (hookshot, the Insert menu) a setting changed from the game's side, kept in the options file: 7 the mouse's sensitivity
       in percent (the - and = keys, host/nn_hid.c) */
    void (*option_set)(int id, int value);
    /* (version 14) one coherent camera-jitter sample, without per-axis queries */
    void (*jitter_sample)(MkwVkJitter *out);
    /* (version 16, hookshot) the control bridge (host/control.c, docs/control.md) */
    /* the presents replayed so far, the draws recorded since the start, and the picture's size (the window's swapchain, or
       the offscreen image's) */
    void (*frame_info)(int64_t *presents, int64_t *draws, int *width, int *height);
    /* a PNG of the first present replayed after present `after` (-1: the next one), RX_VK_SHOTS' size, written to
       path on a thread of its own, which then calls done(ctx, the present, 1 when the file was written). 0: not taken
       (too many waiting) */
    int (*shot)(const char *path, int64_t after, void (*done)(void *ctx, int64_t present, int ok), void *ctx);
    /* the Insert menu's settings rows (shown on this PC; not the headings or the debug tools): the index-th, to list them (0:
       past the last; an index is no name, rows come and go), and the one whose hookshot_options.ini key is key set to value
       as the menu's Left and Right set it, kept in the options file, out the row after it (1 set, 0 no such row, -1 nothing
       to choose on this PC, -2 no step of a list row reaches value here, left as it was) */
    int (*setting)(int index, MkwVkSetting *out);
    int (*setting_set)(const char *key, int value, MkwVkSetting *out);
    /* (version 21, hookshot: 20 is the host's screen_size, which main added while this was 20 on its branch) the game gave a program its shaders (nvnProgramSetShaders, nvnProgramInitializeFromBuilder), on the
       game's thread, before any draw uses it: what the back end kept ready for it can be loaded now (gpu/vk/vk_programs.cpp).
       Its stages' code and control sections are in the game's memory at this call */
    void (*nvn_program_created)(const nvn_prog *p);
} MkwVkRenderer;

/* the DLL's one export: null when Vulkan is not usable (the executable then falls back to WebGPU) */
typedef const MkwVkRenderer *(*mkwvk_init_fn)(const MkwVkHost *host);
#ifdef MKWVK_BUILDING
#ifdef _WIN32
__declspec(dllexport) const MkwVkRenderer *mkwvk_init(const MkwVkHost *host);
#else
__attribute__((visibility("default"))) const MkwVkRenderer *mkwvk_init(const MkwVkHost *host);
#endif
#endif

#ifndef _WIN32
/* (linux) what start() is given in place of a window handle (host/posix/display_sdl.c): the window makes the
   surface (SDL_Vulkan_CreateSurface: X11 or Wayland) and says its size in pixels */
#define MKWVK_WINDOW_VERSION 3
typedef struct MkwVkWindow {
    uint32_t version;   /* MKWVK_WINDOW_VERSION */
    int (*create_surface)(void *window, void *instance, void *surface_out);   /* (VkInstance, VkSurfaceKHR *): 1 if made */
    void (*drawable_size)(void *window, int *width, int *height);
    void *window;
    /* (version 2) the refresh rate of the display the window is on, in mHz; 0 when not known (frame generation's Auto) */
    int (*refresh_mhz)(void *window);
    /* (version 3) the desktop's size in pixels, 0 x 0 when not known (the Quality preset Auto (this PC)) */
    void (*desktop_size)(void *window, int *width, int *height);
} MkwVkWindow;
#endif

#ifdef __cplusplus
}
#endif
