/* SDL 1.2 recreates the GL context through SetVideoMode. Keep the existing
 * Windows drawable for windowed and borderless changes. */
#ifdef _WIN32
static qboolean GLimp_ResizeDrawable(SDL_Surface *surface, int width, int height, qboolean noborder) {
    SDL_SysWMinfo info;
    SDL_Event event;
    RECT oldRect, frame, client = {0};
    MONITORINFO monitor;
    LONG oldStyle, style, exStyle;
    int x, y;
    const Uint32 oldFlags = surface->flags;
    const UINT positionFlags = SWP_NOZORDER | SWP_NOACTIVATE |
                               SWP_FRAMECHANGED | SWP_NOSENDCHANGING;

    SDL_VERSION(&info.version);
    if (!SDL_GetWMInfo(&info) || !GetWindowRect(info.window, &oldRect)) {
        return qfalse;
    }

    oldStyle = GetWindowLong(info.window, GWL_STYLE);
    exStyle = GetWindowLong(info.window, GWL_EXSTYLE);
    style = oldStyle & ~(WS_POPUP | WS_OVERLAPPEDWINDOW);
    style |= noborder ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    if (!noborder && !r_allowResize->integer) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }

    SetRect(&frame, 0, 0, width, height);
    if (!AdjustWindowRectEx(&frame, style, FALSE, exStyle)) {
        return qfalse;
    }
    x = oldRect.left;
    y = oldRect.top;
    monitor.cbSize = sizeof(monitor);
    if (r_centerWindow->integer &&
        GetMonitorInfo(MonitorFromWindow(info.window, MONITOR_DEFAULTTONEAREST), &monitor)) {
        RECT area = noborder ? monitor.rcMonitor : monitor.rcWork;
        x = area.left + ((area.right - area.left) - (frame.right - frame.left)) / 2;
        y = area.top + ((area.bottom - area.top) - (frame.bottom - frame.top)) / 2;
        if (x < area.left) x = area.left;
        if (y < area.top) y = area.top;
    }

    /* SDL pins non-resizable windows to the old dimensions in its Win32
     * window procedure. Allow this programmatic resize without a mode reset. */
    surface->flags |= SDL_RESIZABLE;
    SetWindowLong(info.window, GWL_STYLE, style);
    if (!SetWindowPos(info.window, NULL, x, y, frame.right - frame.left,
                      frame.bottom - frame.top, positionFlags) ||
        !GetClientRect(info.window, &client) ||
        client.right != width || client.bottom != height) {
        ri.Printf(PRINT_ALL, "LIVE GRAPHICS: window resize rejected (requested %dx%d, actual %ldx%ld)\n",
                  width, height, client.right, client.bottom);
        SetWindowLong(info.window, GWL_STYLE, oldStyle);
        SetWindowPos(info.window, NULL, oldRect.left, oldRect.top,
                     oldRect.right - oldRect.left, oldRect.bottom - oldRect.top, positionFlags);
        surface->flags = oldFlags;
        return qfalse;
    }
    surface->w = width;
    surface->h = height;
    surface->clip_rect.w = width;
    surface->clip_rect.h = height;
    surface->flags = (oldFlags & ~SDL_NOFRAME) | (noborder ? SDL_NOFRAME : 0);

    /* Avoid handling the resize a second time in the input loop. */
    SDL_PumpEvents();
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_VIDEORESIZEMASK) > 0) {}
    return qtrue;
}

static qboolean GLimp_SetLiveSwapInterval(void) {
    typedef PROC (WINAPI *getProc_t)(LPCSTR);
    typedef BOOL (WINAPI *swap_t)(int);
    HMODULE module = GetModuleHandleA("opengl32.dll");
    getProc_t get = module ? (getProc_t)GetProcAddress(module, "wglGetProcAddress") : NULL;
    swap_t swap = get ? (swap_t)get("wglSwapIntervalEXT") : NULL;
    return swap && swap(r_swapInterval->integer);
}
#endif

qboolean GLimp_ApplyLiveVideo(int width, int height, qboolean fullscreen,
                            qboolean noborder, qboolean swapChanged) {
    SDL_Surface *surface = SDL_GetVideoSurface();
    qboolean resize;
    if (!surface || fullscreen != glConfig.isFullscreen) {
        ri.Printf(PRINT_ALL, "LIVE GRAPHICS: display mode switch requires a context rebuild\n");
        return qfalse;
    }
    resize = width != glConfig.vidWidth || height != glConfig.vidHeight;
    if (fullscreen && resize) {
        ri.Printf(PRINT_ALL, "LIVE GRAPHICS: exclusive fullscreen resolution requires a context rebuild\n");
        return qfalse;
    }

    resize = resize || (!fullscreen && !!(surface->flags & SDL_NOFRAME) != !!noborder);
#ifdef _WIN32
    if (resize && !GLimp_ResizeDrawable(surface, width, height, noborder)) return qfalse;
    if (swapChanged && !GLimp_SetLiveSwapInterval()) return qfalse;
    return qtrue;
#else
    return !resize && !swapChanged;
#endif
}
