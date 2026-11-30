#include "hook.h"

#include <stdio.h>
#include <string.h>

static int fails;

static void expect(int cond, const char *name)
{
    if (!cond) {
        fprintf(stderr, "fail %s\n", name);
        fails++;
    }
}

static struct engine_hook_state state;

static void reset(void)
{
    engine_hook_init(&state);
}

static struct engine_hook_sample key_sample(uint32_t vk, uint32_t scan, uint32_t flags,
                                            uint32_t msg, int64_t now)
{
    struct engine_hook_sample sample;

    memset(&sample, 0, sizeof sample);
    sample.kind = ENGINE_HOOK_KEY;
    sample.vk = vk;
    sample.scan = scan;
    sample.flags = flags;
    sample.msg = msg;
    sample.now = now;
    return sample;
}

static void check_names(void)
{
    expect(engine_key_name(0) == NULL, "empty id has no name");
    expect(engine_key_name(0x01) == NULL, "unnamed id is omitted");
    expect(strcmp(engine_key_name(0x42), "b") == 0, "vk b");
    expect(strcmp(engine_key_name(0x20), "space") == 0, "vk space");
    expect(strcmp(engine_key_name(0x70), "f1") == 0, "vk f1");
    expect(strcmp(engine_key_name(0x7B), "f12") == 0, "vk f12");
    expect(strcmp(engine_key_name(0xA0), "LShift") == 0, "vk left shift");
    expect(strcmp(engine_key_name(0xA1), "RShift") == 0, "vk right shift");
    expect(strcmp(engine_key_name(0xA2), "LCtrl") == 0, "ctrl name is LCtrl");
    expect(strcmp(engine_key_name(0x0D), "enter") == 0, "vk enter");
    expect(strcmp(engine_key_name(ENGINE_KEY_NUMPAD_ENTER), "numpadenter") == 0, "numpad enter");
    expect(strcmp(engine_key_name(ENGINE_KEY_LBUTTON), "LButton") == 0, "left button");
    expect(strcmp(engine_key_name(ENGINE_KEY_XBUTTON2), "XButton2") == 0, "x2");
    expect(strcmp(engine_key_name(0x30), "0") == 0, "digit");
}

static void check_resolve(void)
{
    expect(engine_resolve_key(0x10, 0x36, 0) == 0xA1, "right scan is RShift");
    expect(engine_resolve_key(0x10, 0x2A, 0) == 0xA0, "left scan is LShift");
    expect(engine_resolve_key(0x11, 0x1D, 1) == 0xA3, "extended ctrl is RCtrl");
    expect(engine_resolve_key(0x11, 0x1D, 0) == 0xA2, "ctrl is LCtrl");
    expect(engine_resolve_key(0x12, 0, 1) == 0xA5, "extended alt is RAlt");
    expect(engine_resolve_key(0x12, 0, 0) == 0xA4, "alt is LAlt");
    expect(engine_resolve_key(0x5B, 0, 0) == 0x5B, "left win");
    expect(engine_resolve_key(0x5C, 0, 0) == 0x5C, "right win");
    expect(engine_resolve_key(0x0D, 0x1C, 1) == ENGINE_KEY_NUMPAD_ENTER, "numpad enter id");
    expect(engine_resolve_key(0x0D, 0x1C, 0) == 0x0D, "enter stays enter");
    expect(engine_resolve_key(0x42, 0x30, 0) == 0x42, "letter stays the virtual key");
    expect(engine_resolve_key(0, 0, 0) == 0, "vk 0 is empty");
    expect(engine_is_mouse_button(ENGINE_KEY_MBUTTON) == 1, "middle is a mouse button");
    expect(engine_is_mouse_button(0x42) == 0, "a letter is not a mouse button");
    expect(engine_resolve_mouse(ENGINE_MSG_XBUTTONDOWN, 1u << 16, NULL) == ENGINE_KEY_XBUTTON1,
           "high word 1 is mouse 4");
    expect(engine_resolve_mouse(ENGINE_MSG_XBUTTONDOWN, 2u << 16, NULL) == ENGINE_KEY_XBUTTON2,
           "high word 2 is mouse 5");
    expect(engine_resolve_mouse(ENGINE_MSG_XBUTTONDOWN, 1u, NULL) == ENGINE_KEY_XBUTTON1,
           "low word 1 is mouse 4");
    expect(engine_resolve_mouse(ENGINE_MSG_XBUTTONDOWN, 2u, NULL) == ENGINE_KEY_XBUTTON2,
           "low word 2 is mouse 5");
    expect(engine_resolve_mouse(ENGINE_MSG_XBUTTONUP, 2u, NULL) == ENGINE_KEY_XBUTTON2,
           "mouse 5 up uses the same word");
}

static void check_trigger_rules(void)
{
    struct engine_swallow_rule rule;
    int swallow = 0;
    int pass = 0;

    expect(engine_can_trigger(0) == 0, "an empty trigger is not a key");
    expect(engine_can_trigger(0x42) == 1, "a letter can trigger");
    expect(engine_can_trigger(ENGINE_KEY_MBUTTON) == 1, "middle can trigger");
    expect(engine_can_trigger(ENGINE_KEY_XBUTTON1) == 1, "side button can trigger");
    expect(engine_can_trigger(ENGINE_KEY_LBUTTON) == 0, "left click is not a trigger");
    expect(engine_can_trigger(ENGINE_KEY_RBUTTON) == 0, "right click is not a trigger");
    expect(engine_can_trigger(ENGINE_KEY_XBUTTON2) == 1, "second side button can trigger");
    expect(engine_can_trigger(ENGINE_KEY_PAUSE) == 0, "pause is not a trigger");
    expect(engine_panic_edge(ENGINE_KEY_PAUSE, 0, 1) == 1, "pause down is panic");
    expect(engine_panic_edge(ENGINE_KEY_PAUSE, 1, 1) == 0, "pause repeat is not a new panic");
    expect(engine_panic_edge(ENGINE_KEY_PAUSE, 1, 0) == 0, "pause up is not panic");
    expect(engine_panic_edge(0x42, 0, 1) == 0, "a letter is not panic");

    rule.is_trigger = 1;
    rule.focus_ok = 1;
    rule.pass = 0;
    engine_swallow_for_trigger(&rule, &swallow, &pass);
    expect(swallow == 1 && pass == 0, "software and board swallow a focused trigger");
    rule.focus_ok = 0;
    engine_swallow_for_trigger(&rule, &swallow, &pass);
    expect(swallow == 0, "unmatched focus does not swallow");
    rule.focus_ok = 1;
    rule.pass = 1;
    engine_swallow_for_trigger(&rule, &swallow, &pass);
    expect(swallow == 0 && pass == 1, "a pass count lets the key through");
    rule.is_trigger = 0;
    rule.pass = 0;
    engine_swallow_for_trigger(&rule, &swallow, &pass);
    expect(swallow == 0, "a key that is not a trigger is not swallowed");
}

static void check_focus(void)
{
    expect(engine_focus_match("Dawnwalker.exe", "Dawnwalker-Win64-Shipping.exe") == 1,
           "ue shipping matches editor exe");
    expect(engine_focus_match("Dawnwalker-Win64-Shipping.exe", "Dawnwalker.exe") == 1,
           "ue editor matches shipping exe");
    expect(engine_focus_match("notepad.exe", "notepad++.exe") == 0,
           "notepad does not match notepad++");
    expect(engine_focus_match("Notepad.exe", "NOTEPAD.EXE") == 1,
           "focus match ignores case");
    expect(engine_focus_match("Notepad.exe", "C:\\Windows\\System32\\notepad.exe") == 1,
           "focus match uses the file name");
    expect(engine_focus_match("C:/Windows/notepad.exe", "notepad.exe") == 1,
           "a path in focusExe still matches the file name");
    expect(engine_focus_match("chrome.exe", "Dawnwalker.exe") == 0,
           "unrelated exe does not match");
    expect(engine_focus_swallow("", "notepad.exe", NULL) == 1,
           "no focus restriction swallows");
    expect(engine_focus_swallow(NULL, "MacroShell.exe", NULL) == 0,
           "the editor window does not swallow keys");
    expect(engine_focus_swallow("", "msedgewebview2.exe", "MacroShell.exe") == 0,
           "webview host does not swallow");
    expect(engine_focus_swallow("", "msedgewebview2.exe", "notepad.exe") == 1,
           "a webview owned by another process swallows");
    expect(engine_focus_swallow("___never___.exe", "notepad.exe", NULL) == 0,
           "unmatched focus does not swallow");
    expect(engine_focus_swallow("Game.exe", "Game-Win64-Shipping.exe", NULL) == 1,
           "shipping exe still matches the stem");
    expect(engine_focus_swallow("Game.exe", "", NULL) == 0,
           "a set focus does not swallow an empty foreground");
}

static void check_watch_plan(void)
{
    struct engine_hook_watch_in in;
    struct engine_hook_watch_out out;

    memset(&in, 0, sizeof in);
    in.silence = 8000;
    in.now = 9000;
    engine_hook_watch(&in, &out);
    expect(out.count == 2
           && out.op[0] == ENGINE_HOOK_RAISE_KEY
           && out.op[1] == ENGINE_HOOK_RAISE_MOUSE,
           "a missing keyboard hook re-raises both");

    in.key_installed = 1;
    in.suspect = 1;
    engine_hook_watch(&in, &out);
    expect(out.clear_suspect == 1 && out.count == 2,
           "a profile parse puts both hooks back");

    in.suspect = 0;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "idle engine leaves a live hook");

    in.running = 1;
    in.key_stamp = 1;
    in.need_mouse = 0;
    in.silence = 8000;
    in.now = 7999;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "7.998 s of keyboard quiet keeps the hook");
    in.now = 8001;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_KEY && out.silent == 1,
           "8 s of keyboard quiet reinstalls the hook, like AHK");
    in.silence_at = 8001;
    in.now = 16000;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "the next silence raise waits a full 8 s");
    in.now = 16001;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.silent == 1, "a hook still quiet 8 s later is raised again");
    in.silence_at = 0;
    in.running = 0;
    in.now = 9000;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "disarmed and idle never raises on silence");
    in.running = 1;

    in.need_mouse = 1;
    in.mouse_installed = 1;
    in.mouse_stamp = 5000;
    in.key_stamp = 1;
    in.now = 9000;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "a recent click keeps a quiet keyboard hook, like AHK");

    in.mouse_stamp = 1;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_KEY,
           "a quiet mouse does not keep a quiet keyboard hook");

    in.mouse_installed = 0;
    in.key_stamp = 8000;
    in.mouse_stamp = 0;
    in.now = 9000;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_MOUSE && out.silent == 0,
           "a missing mouse hook is installed");

    in.need_mouse = 1;
    in.mouse_installed = 0;
    in.running = 1;
    in.key_stamp = 1;
    in.mouse_stamp = 1;
    in.now = 20000;
    in.silence = 8000;
    engine_hook_watch(&in, &out);
    expect(out.count == 2 && out.op[0] == ENGINE_HOOK_RAISE_MOUSE &&
               out.op[1] == ENGINE_HOOK_RAISE_KEY,
           "a missing mouse hook and a silent keyboard hook are both raised");

    in.need_mouse = 0;
    in.mouse_installed = 1;
    in.key_stamp = 9000;
    in.mouse_stamp = 9000;
    in.now = 9500;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_MOUSE,
           "a keyboard-only profile removes the mouse hook");

    memset(&in, 0, sizeof in);
    in.key_installed = 1;
    in.mouse_installed = 1;
    in.need_mouse = 1;
    in.desktop = 1;
    in.key_stamp = 1;
    in.mouse_stamp = 1;
    in.now = 9000;
    in.silence = 8000;
    engine_hook_watch(&in, &out);
    expect(out.count == 2 && out.op[0] == ENGINE_HOOK_RAISE_KEY &&
               out.op[1] == ENGINE_HOOK_RAISE_MOUSE,
           "returning from the lock screen reinstalls both hooks");

    memset(&in, 0, sizeof in);
    in.key_installed = 1;
    in.mouse_installed = 1;
    in.need_mouse = 1;
    in.armed = 1;
    in.switched = 1;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_MOUSE,
           "a config switch reinstalls the mouse hook");

    in.switched = 0;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "the same mouse config does not reinstall again");

    in.need_mouse = 0;
    in.switched = 1;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_MOUSE,
           "switching to a keyboard-only config drops the mouse hook");

    in.armed = 0;
    in.running = 0;
    in.pending = 0;
    in.need_mouse = 1;
    in.mouse_installed = 1;
    in.switched = 1;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "an idle config switch leaves the hook alone");
}

static int pop_id(struct engine_finger *finger)
{
    return engine_event_pop(&state, finger);
}

static void check_classify(void)
{
    struct engine_hook_sample sample;
    struct engine_hook_decision decision;
    struct engine_finger finger;
    uint8_t *bits;
    int i;

    reset();
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 50);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 1 && decision.swallow == 0 && decision.wake == 0,
           "a physical press is queued without a wake");
    expect(pop_id(&finger) == 1 && finger.id == 0x42 && finger.down == 1 && finger.qpc == 50,
           "physical press tracked");
    sample.msg = ENGINE_MSG_KEYUP;
    sample.now = 60;
    engine_hook_classify(&state, &sample, &decision);
    expect(pop_id(&finger) == 1 && finger.down == 0, "physical release tracked");

    sample = key_sample(0x42, 0x30, ENGINE_KEY_INJECTED, ENGINE_MSG_KEYDOWN, 70);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "a sent key cannot press the trigger");
    expect(atomic_load_explicit(&state.key_stamp, memory_order_acquire) == 70,
           "injected input still marks the keyboard hook alive");

    sample = key_sample(0x42, 0x30, 0x02, ENGINE_MSG_KEYDOWN, 71);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "lower integrity injected input is not a finger");

    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 80);
    sample.extra = ENGINE_EXTRA_ECHO;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0 && decision.swallow == 0,
           "echo extra info is not a finger");

    expect(engine_echo_push(&state, 0x42, 1, 150) == 1, "echo token stored");
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 150);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "hid echo matches a board tap");
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 1, "hid echo is consumed once");
    expect(pop_id(&finger) == 1 && finger.id == 0x42, "a second tap inside the window is a finger");

    reset();
    expect(engine_echo_push(&state, 0x42, 1, 150) == 1, "echo token stored again");
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 151);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 1, "a tap after the echo window is a finger");
    pop_id(&finger);

    reset();
    sample = key_sample(0x10, 0x36, 0, ENGINE_MSG_KEYDOWN, 10);
    engine_hook_classify(&state, &sample, &decision);
    expect(pop_id(&finger) == 1 && finger.id == 0xA1, "queued right shift");

    sample = key_sample(0x0D, 0x1C, ENGINE_KEY_EXTENDED, ENGINE_MSG_KEYDOWN, 11);
    engine_hook_classify(&state, &sample, &decision);
    expect(pop_id(&finger) == 1 && finger.id == ENGINE_KEY_NUMPAD_ENTER, "queued numpad enter");

    bits = engine_swallow_begin(&state);
    engine_swallow_set(bits, 0x42, 1, 0);
    engine_swallow_publish(&state);
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 12);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 1 && decision.enqueued == 1, "keyboard hook swallows from the map");
    pop_id(&finger);

    bits = engine_swallow_begin(&state);
    engine_swallow_set(bits, 0x42, 1, 1);
    engine_swallow_publish(&state);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 0 && decision.enqueued == 1, "pass bit wins over swallow");
    pop_id(&finger);

    memset(&sample, 0, sizeof sample);
    sample.kind = ENGINE_HOOK_MOUSE;
    sample.msg = ENGINE_MSG_MOUSEMOVE;
    sample.now = 90;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "mouse move is not an event");
    expect(atomic_load_explicit(&state.mouse_stamp, memory_order_acquire) == 0,
           "mouse move does not mark the mouse hook");

    sample.msg = ENGINE_MSG_MOUSEWHEEL;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "vertical wheel is not an event");
    sample.msg = ENGINE_MSG_MOUSEHWHEEL;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "horizontal wheel is not an event");

    bits = engine_swallow_begin(&state);
    engine_swallow_set(bits, ENGINE_KEY_LBUTTON, 1, 0);
    engine_swallow_set(bits, ENGINE_KEY_RBUTTON, 1, 0);
    engine_swallow_set(bits, ENGINE_KEY_MBUTTON, 1, 0);
    engine_swallow_publish(&state);
    sample.msg = ENGINE_MSG_LBUTTONDOWN;
    sample.now = 100;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 0 && decision.enqueued == 1, "left click always passes");
    expect(pop_id(&finger) == 1 && finger.id == ENGINE_KEY_LBUTTON && finger.down == 1,
           "left button queued");
    sample.msg = ENGINE_MSG_RBUTTONDOWN;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 0 && decision.enqueued == 1, "right click always passes");
    pop_id(&finger);
    sample.msg = ENGINE_MSG_MBUTTONDOWN;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 1 && decision.enqueued == 1, "a mapped middle click is swallowed");
    pop_id(&finger);
    expect(atomic_load_explicit(&state.mouse_stamp, memory_order_acquire) == 100,
           "a button marks the mouse hook");

    sample.msg = ENGINE_MSG_XBUTTONDOWN;
    sample.mouse_data = 2u << 16;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.swallow == 0 && decision.enqueued == 1, "an unmapped side button is passed");
    expect(pop_id(&finger) == 1 && finger.id == ENGINE_KEY_XBUTTON2, "x2 queued");
    sample.mouse_data = 2u;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 1, "low word mouse 5 is queued");
    expect(pop_id(&finger) == 1 && finger.id == ENGINE_KEY_XBUTTON2, "low word mouse 5 is mouse 5");
    sample.mouse_data = 1u;
    engine_hook_classify(&state, &sample, &decision);
    expect(pop_id(&finger) == 1 && finger.id == ENGINE_KEY_XBUTTON1, "low word mouse 4 is mouse 4");

    sample.msg = ENGINE_MSG_LBUTTONDOWN;
    sample.flags = ENGINE_MOUSE_INJECTED;
    sample.mouse_data = 0;
    sample.extra = 0;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0, "an injected click is not a finger");

    sample.flags = 0;
    sample.extra = ENGINE_EXTRA_ECHO;
    sample.msg = ENGINE_MSG_XBUTTONDOWN;
    sample.mouse_data = 1u << 16;
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0 && decision.swallow == 0, "a sent side button is not a finger");

    {
        static const uint32_t msgs[] = {
            ENGINE_MSG_LBUTTONDOWN, ENGINE_MSG_RBUTTONDOWN, ENGINE_MSG_MBUTTONDOWN,
            ENGINE_MSG_XBUTTONDOWN, ENGINE_MSG_XBUTTONDOWN
        };
        static const uint32_t data[] = { 0, 0, 0, 1u << 16, 2u << 16 };
        static const uint16_t ids[] = {
            ENGINE_KEY_LBUTTON, ENGINE_KEY_RBUTTON, ENGINE_KEY_MBUTTON,
            ENGINE_KEY_XBUTTON1, ENGINE_KEY_XBUTTON2
        };
        int b;

        for (b = 0; b < 5; b++) {
            memset(&sample, 0, sizeof sample);
            sample.kind = ENGINE_HOOK_MOUSE;
            sample.msg = msgs[b];
            sample.mouse_data = data[b];
            sample.now = 110;
            engine_hook_classify(&state, &sample, &decision);
            expect(decision.enqueued == 1 && pop_id(&finger) == 1 && finger.id == ids[b] &&
                       finger.down == 1,
                   "every mouse button can be a finger");
        }
    }

    reset();
    engine_hook_set_wake(&state, 1);
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 5);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.wake == 1, "playback is woken when it asked");
    pop_id(&finger);
    engine_hook_set_wake(&state, 0);
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.wake == 0, "a disarmed slice does not wake on the key");
    pop_id(&finger);

    reset();
    sample = key_sample(0x42, 0x30, 0, ENGINE_MSG_KEYDOWN, 1);
    for (i = 0; i < (int)ENGINE_EVENT_CAP; i++)
        engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 1 && engine_event_overflow(&state) == 0, "the ring holds 1024");
    engine_hook_classify(&state, &sample, &decision);
    expect(decision.enqueued == 0 && engine_event_overflow(&state) == 1,
           "a full ring latches overflow and returns");
    for (i = 0; i < (int)ENGINE_EVENT_CAP; i++)
        expect(pop_id(&finger) == 1, "queued events stay in order");
    expect(pop_id(&finger) == 0, "the overflowed event was not stored");
    engine_event_clear_overflow(&state);
    expect(engine_event_overflow(&state) == 0, "overflow can be cleared");
}

static void check_ops(void)
{
    struct engine_hook_watch_out plan;
    struct engine_hook_watch_out got;

    reset();
    memset(&plan, 0, sizeof plan);
    plan.count = 2;
    plan.op[0] = ENGINE_HOOK_RAISE_KEY;
    plan.op[1] = ENGINE_HOOK_RAISE_MOUSE;
    engine_hook_post_ops(&state, &plan);
    memset(&plan, 0, sizeof plan);
    plan.count = 1;
    plan.op[0] = ENGINE_HOOK_RAISE_MOUSE;
    engine_hook_post_ops(&state, &plan);
    expect(engine_hook_take_ops(&state, &got) == 1 && got.op[0] == ENGINE_HOOK_RAISE_MOUSE,
           "the latest raise plan wins");
    expect(engine_hook_take_ops(&state, &got) == 0, "the plan is taken once");
}

static void set_map(uint16_t id, int swallow)
{
    uint8_t *bits = engine_swallow_begin(&state);

    if (id)
        engine_swallow_set(bits, id, swallow, 0);
    engine_swallow_publish(&state);
}

static struct engine_hook_decision win_key(uint32_t vk, uint32_t msg, int64_t now)
{
    struct engine_hook_sample sample = key_sample(vk, vk, ENGINE_KEY_EXTENDED, msg, now);
    struct engine_hook_decision decision;
    struct engine_finger finger;

    engine_hook_classify(&state, &sample, &decision);
    while (pop_id(&finger))
        ;
    return decision;
}

/* Fortnite Test triggers on LWin. A swallowed Win never reaches the shell,
   so the Start menu cannot open. An up follows its own down, so a focus
   change mid-hold cannot leave Win, or any key, stuck in Windows. A Win
   down that Windows did see, with a swallowed key before its up, is masked
   the way AHK's #MenuMaskKey does it. */
static void check_win_key(void)
{
    struct engine_hook_decision d;

    reset();
    set_map(0x5B, 1);
    d = win_key(0x5B, ENGINE_MSG_KEYDOWN, 10);
    expect(d.swallow == 1 && d.enqueued == 1 && d.mask_win == 0, "a LWin trigger down is swallowed and queued");
    d = win_key(0x5B, ENGINE_MSG_KEYDOWN, 40);
    expect(d.swallow == 1, "a LWin auto-repeat stays swallowed");
    set_map(0, 0);
    d = win_key(0x5B, ENGINE_MSG_KEYUP, 50);
    expect(d.swallow == 1 && d.mask_win == 0,
           "the up of a swallowed LWin is swallowed after a focus change, so Start does not see a lone up");

    d = win_key(0x5C, ENGINE_MSG_KEYDOWN, 60);
    expect(d.swallow == 0, "RWin passes when it is not a trigger");
    set_map(0x5C, 1);
    d = win_key(0x5C, ENGINE_MSG_KEYUP, 70);
    expect(d.swallow == 0 && d.mask_win == 0,
           "the up of a passed RWin passes even when RWin became a trigger, so it does not stick");

    set_map(0x41, 1);
    d = win_key(0x5B, ENGINE_MSG_KEYDOWN, 80);
    expect(d.swallow == 0, "LWin passes when only a is a trigger");
    d = win_key(0x41, ENGINE_MSG_KEYDOWN, 90);
    expect(d.swallow == 1, "a is swallowed while Windows holds LWin");
    d = win_key(0x41, ENGINE_MSG_KEYUP, 100);
    d = win_key(0x5B, ENGINE_MSG_KEYUP, 110);
    expect(d.swallow == 1 && d.mask_win == 0x5B,
           "that LWin up is held back and masked, so Start does not open");

    d = win_key(0x5B, ENGINE_MSG_KEYDOWN, 120);
    d = win_key(0x5B, ENGINE_MSG_KEYUP, 130);
    expect(d.swallow == 0 && d.mask_win == 0, "a plain LWin tap still opens Start");

    reset();
    set_map(ENGINE_KEY_XBUTTON2, 1);
    {
        struct engine_hook_sample sample;
        struct engine_hook_decision md;
        struct engine_finger finger;

        memset(&sample, 0, sizeof sample);
        sample.kind = ENGINE_HOOK_MOUSE;
        sample.msg = ENGINE_MSG_XBUTTONDOWN;
        sample.mouse_data = 2u << 16;
        sample.now = 200;
        engine_hook_classify(&state, &sample, &md);
        expect(md.swallow == 1, "mouse 5 trigger down is swallowed");
        set_map(0, 0);
        sample.msg = ENGINE_MSG_XBUTTONUP;
        sample.now = 210;
        engine_hook_classify(&state, &sample, &md);
        expect(md.swallow == 1, "its up follows the down after the map changed");
        while (pop_id(&finger))
            ;
    }
}

/* The silent keyboard hook line. Raw Input sees keys that a hook Windows
   removed misses, so a raw key well after the hook's last one is a drop. */
static void check_watch_verdict(void)
{
    struct engine_hook_watch_in in;
    struct engine_hook_watch_out out;

    memset(&in, 0, sizeof in);
    in.key_installed = 1;
    in.armed = 1;
    in.silence = 8000;
    in.retry = 1000;
    in.key_stamp = 1;
    in.now = 60000;
    in.verdict = ENGINE_SILENCE_IDLE;
    engine_hook_watch(&in, &out);
    expect(out.count == 0 && out.silent == 0,
           "a quiet hook stays when Raw Input saw no key either");

    in.verdict = ENGINE_SILENCE_UNKNOWN;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.silent == 1,
           "with Raw Input off, 8 s of quiet still reinstalls, like AHK");

    in.verdict = ENGINE_SILENCE_DROPPED;
    in.key_stamp = 59500;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.op[0] == ENGINE_HOOK_RAISE_KEY && out.silent == 1,
           "a key the hook missed raises at once, without 8 s of quiet");
    in.silence_at = 59500;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "a dropped hook is raised at most once a second");
    in.now = 60500;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.silent == 1, "a hook still dropped a second later is raised again");

    in.need_mouse = 1;
    in.mouse_installed = 1;
    in.mouse_stamp = 60400;
    in.silence_at = 0;
    engine_hook_watch(&in, &out);
    expect(out.count == 1 && out.silent == 1, "a recent click does not hide a dropped keyboard hook");

    in.armed = 0;
    engine_hook_watch(&in, &out);
    expect(out.count == 0, "disarmed and idle never raises on a drop");
}

static void check_silence_verdict(void)
{
    struct engine_raw_mouse raw;
    const int64_t f = 10000000;

    expect(engine_silence_verdict(0, 5 * f, 9 * f, f) == ENGINE_SILENCE_UNKNOWN,
           "no raw keyboard is unknown");
    expect(engine_silence_verdict(1, 5 * f, 0, f) == ENGINE_SILENCE_IDLE,
           "no raw key at all is idle");
    expect(engine_silence_verdict(1, 5 * f, 5 * f + f / 10, f) == ENGINE_SILENCE_IDLE,
           "a raw key 100 ms after the hook's is the same key");
    expect(engine_silence_verdict(1, 5 * f, 4 * f, f) == ENGINE_SILENCE_IDLE,
           "a raw key before the hook's last key is idle");
    expect(engine_silence_verdict(1, 5 * f, 8 * f, f) == ENGINE_SILENCE_DROPPED,
           "a raw key 3 s after the hook went quiet is a dropped hook");
    expect(strcmp(engine_silence_name(ENGINE_SILENCE_DROPPED), "dropped") == 0 &&
               strcmp(engine_silence_name(ENGINE_SILENCE_IDLE), "idle") == 0 &&
               strcmp(engine_silence_name(ENGINE_SILENCE_UNKNOWN), "unknown") == 0,
           "silence verdict names");
    engine_raw_mouse_init(&raw);
    expect(atomic_load(&raw.keys_ok) == 0 && atomic_load(&raw.key_at) == 0, "raw keys start off");
    engine_raw_keys_set_ok(&raw, 1);
    engine_raw_key_seen(&raw, 42);
    expect(atomic_load(&raw.keys_ok) == 1 && atomic_load(&raw.key_at) == 42, "a raw key is stamped");
}

int main(void)
{
    check_silence_verdict();
    check_watch_verdict();
    check_names();
    check_resolve();
    check_trigger_rules();
    check_focus();
    check_watch_plan();
    check_classify();
    check_win_key();
    check_ops();
    if (fails) {
        fprintf(stderr, "%d failed\n", fails);
        return 1;
    }
    printf("ok\n");
    return 0;
}
