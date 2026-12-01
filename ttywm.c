/*
 * ttyWM - минимальный X11 window manager.
 *
 * Он делает ровно одну вещь: запускает терминал и держит его единственное
 * окно во весь экран. Без панелей, без декораций, без рабочего стола.
 * Когда терминал закрывается, WM завершается — сессия SDDM заканчивается.
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static Display   *dpy;
static int        screen;
static Window     root;
static Window     client = None;
static int        had_client = 0;
static int        root_w, root_h;
static KeyCode    keycode_f4;
static Atom       atom_delete_window;
static Atom       atom_net_wm_check;
static Atom       atom_net_wm_name;
static Atom       atom_utf8_string;

static void spawn_terminal(void)
{
    static const char *const terms[] = {
        "konsole", "xterm", "alacritty", "kitty", "foot", "st", NULL
    };
    pid_t pid = fork();

    if (pid < 0) {
        perror("ttyWM: fork");
        return;
    }
    if (pid != 0)
        return;

    setsid();
    for (int i = 0; terms[i] != NULL; i++) {
        const char *t = terms[i];
        if (strcmp(t, "konsole") == 0)
            execlp("konsole", "konsole", "--separate", "--builtin-profile",
                   "--fullscreen", "--hide-menubar", "--hide-tabbar",
                   "--hide-toolbars", "--notransparency", (char *)NULL);
        else if (strcmp(t, "xterm") == 0)
            execlp("xterm", "xterm", "-fullscreen", (char *)NULL);
        else if (strcmp(t, "alacritty") == 0)
            execlp("alacritty", "alacritty", "--fullscreen", (char *)NULL);
        else if (strcmp(t, "kitty") == 0)
            execlp("kitty", "kitty", "--fullscreen", (char *)NULL);
        else if (strcmp(t, "foot") == 0)
            execlp("foot", "foot", "--fullscreen", (char *)NULL);
        else if (strcmp(t, "st") == 0)
            execlp("st", "st", "-f", (char *)NULL);
    }
    _exit(127);
}

static void set_fullscreen(Window w)
{
    XSetWindowAttributes wa;

    wa.border_pixel   = 0;
    wa.background_pixel = 0;   /* чёрный фон */
    XChangeWindowAttributes(dpy, w, CWBorderPixel | CWBackPixel, &wa);
    XSetWindowBorderWidth(dpy, w, 0);
    XMoveResizeWindow(dpy, w, 0, 0,
                      (unsigned int)root_w, (unsigned int)root_h);
    XRaiseWindow(dpy, w);
}

static void manage(Window w)
{
    if (client != None && client != w) {
        /* только одно окно: всё лишнее убиваем */
        XKillClient(dpy, w);
        return;
    }

    client = w;
    had_client = 1;
    XSelectInput(dpy, w, StructureNotifyMask | PropertyChangeMask);
    set_fullscreen(w);
    XMapWindow(dpy, w);
    XSetInputFocus(dpy, w, RevertToParent, CurrentTime);
    XFlush(dpy);
}

static void send_delete(Window w)
{
    XEvent ev;

    memset(&ev, 0, sizeof(ev));
    ev.xclient.type         = ClientMessage;
    ev.xclient.window       = w;
    ev.xclient.message_type = atom_delete_window;
    ev.xclient.format       = 32;
    ev.xclient.data.l[0]    = (long)CurrentTime;
    XSendEvent(dpy, w, False, NoEventMask, &ev);
}

static void init_wm_props(void)
{
    Window wm_check;
    char   name[] = "ttyWM";

    atom_net_wm_check   = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
    atom_net_wm_name    = XInternAtom(dpy, "_NET_WM_NAME", False);
    atom_utf8_string    = XInternAtom(dpy, "UTF8_STRING", False);
    atom_delete_window  = XInternAtom(dpy, "WM_DELETE_WINDOW", False);

    wm_check = XCreateSimpleWindow(dpy, root, -1, -1, 1, 1, 0, 0, 0);
    XChangeProperty(dpy, wm_check, atom_net_wm_check,
                    XA_WINDOW, 32, PropModeReplace,
                    (unsigned char *)&wm_check, 1);
    XChangeProperty(dpy, wm_check, atom_net_wm_name,
                    atom_utf8_string, 8, PropModeReplace,
                    (unsigned char *)name, (int)strlen(name));
    XChangeProperty(dpy, root, atom_net_wm_check,
                    XA_WINDOW, 32, PropModeReplace,
                    (unsigned char *)&wm_check, 1);
    XChangeProperty(dpy, root, atom_net_wm_name,
                    atom_utf8_string, 8, PropModeReplace,
                    (unsigned char *)name, (int)strlen(name));
}

int main(void)
{
    dpy = XOpenDisplay(NULL);
    if (dpy == NULL) {
        fprintf(stderr, "ttyWM: не удалось открыть Display (нет X-сервера?)\n");
        return 1;
    }

    screen = DefaultScreen(dpy);
    root   = RootWindow(dpy, screen);
    root_w = DisplayWidth(dpy, screen);
    root_h = DisplayHeight(dpy, screen);

    init_wm_props();
    keycode_f4 = XKeysymToKeycode(dpy, XK_F4);

    /* становимся WM: перехватываем создание/изменение окон */
    XSelectInput(dpy, root, SubstructureRedirectMask | SubstructureNotifyMask);
    XSync(dpy, False);

    /* Alt+F4 — закрыть консоль (и тем самым выйти из сессии) */
    XGrabKey(dpy, keycode_f4, Mod1Mask, root, True,
             GrabModeAsync, GrabModeAsync);

    spawn_terminal();

    for (;;) {
        XEvent ev;
        XNextEvent(dpy, &ev);

        switch (ev.type) {
        case MapRequest:
            manage(ev.xmaprequest.window);
            break;

        case ConfigureRequest: {
            XConfigureRequestEvent *r = &ev.xconfigurerequest;
            XWindowChanges wc;
            int mask = r->value_mask;

            if (r->window == client) {
                wc.x            = 0;
                wc.y            = 0;
                wc.width        = root_w;
                wc.height       = root_h;
                wc.border_width = 0;
                mask |= CWX | CWY | CWWidth | CWHeight | CWBorderWidth;
            } else {
                wc.x            = r->x;
                wc.y            = r->y;
                wc.width        = r->width;
                wc.height       = r->height;
                wc.border_width = r->border_width;
            }
            wc.sibling   = r->above;
            wc.stack_mode = r->detail;
            XConfigureWindow(dpy, r->window, mask, &wc);
            break;
        }

        case DestroyNotify:
            if (ev.xdestroywindow.window == client)
                client = None;
            break;

        case UnmapNotify:
            if (ev.xunmap.window == client)
                client = None;
            break;

        case ButtonPress:
            if (client != None) {
                XRaiseWindow(dpy, client);
                XSetInputFocus(dpy, client, RevertToParent, CurrentTime);
            }
            break;

        case KeyPress:
            if (ev.xkey.keycode == keycode_f4 &&
                (ev.xkey.state & Mod1Mask) && client != None)
                send_delete(client);
            break;

        default:
            break;
        }

        if (had_client && client == None)
            break;   /* консоль закрыта — завершаем сессию */
    }

    XCloseDisplay(dpy);
    return 0;
}
