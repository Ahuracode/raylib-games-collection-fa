// host.c - raylib Games Collection for Android
// Launcher menu + compatibility layer (Shim_*) that lets the original desktop
// raylib games run fullscreen, letterboxed, with on-screen touch controls.
// Each game lives in its own shared library (libgame_<id>.so) loaded with dlopen.

#include "raylib.h"
#include <dlfcn.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "fa_ui.h"

#define MAX_VBTN 10
#define MAX_KEYS_PER_BTN 3

typedef struct VBtn {
    const char *label;
    int keys[MAX_KEYS_PER_BTN];
    float x, y;     // center, fraction of screen width / height
    float r;        // radius, fraction of screen height
} VBtn;

typedef struct GameDef {
    const char *id;
    const char *title;
    const char *jam;
    const char *hint;
    int btnCount;
    VBtn btns[MAX_VBTN];
    float lookScale;        // >0: drag on screen acts as mouse-look
    bool pointFilter;
} GameDef;

static const GameDef games[] = {
    { "drturtle", "Dr. Turtle & Mr. Gamera", "CEV 2014", "UP / DOWN to change rail, OK to start",
      3, { { "UP", {KEY_UP}, 0.08f, 0.55f, 0.09f }, { "DN", {KEY_DOWN}, 0.08f, 0.80f, 0.09f },
           { "OK", {KEY_ENTER}, 0.92f, 0.80f, 0.09f } }, 0, false },
    { "just_do", "Just Do", "GGJ 2015", "Tap the screen to play",
      0, { {0} }, 0, false },
    { "skully_escape", "Skully Escape", "King GameJam 2015", "Arrows to walk, ACT to open doors / talk",
      4, { { "<", {KEY_LEFT}, 0.07f, 0.80f, 0.09f }, { ">", {KEY_RIGHT}, 0.20f, 0.80f, 0.09f },
           { "ACT", {KEY_SPACE}, 0.92f, 0.80f, 0.09f }, { "OK", {KEY_ENTER}, 0.80f, 0.80f, 0.07f } }, 0, false },
    { "koala_seasons", "Koala Seasons", "emegeme 2015", "Tap to play (touch native)",
      0, { {0} }, 0, false },
    { "wave_collector", "Wave Collector", "GGJ 2017", "Drag to move, WARP to warp",
      1, { { "WARP", {KEY_SPACE}, 0.92f, 0.80f, 0.09f } }, 0, false },
    { "cat_vs_roomba", "Cat vs Roomba", "GGJ 2019", "D-pad drives the roomba, tap to move the cat",
      6, { { "^", {KEY_W, KEY_UP}, 0.11f, 0.58f, 0.07f }, { "v", {KEY_S, KEY_DOWN}, 0.11f, 0.86f, 0.07f },
           { "<", {KEY_A, KEY_LEFT}, 0.04f, 0.72f, 0.07f }, { ">", {KEY_D, KEY_RIGHT}, 0.18f, 0.72f, 0.07f },
           { "OK", {KEY_ENTER}, 0.92f, 0.82f, 0.08f }, { "BEEP", {KEY_SPACE}, 0.92f, 0.58f, 0.07f } }, 0, false },
    { "retro_maze_3d", "Retro Maze 3D", "GGJ 2021", "D-pad to walk, drag to look, OK / START / MAP",
      7, { { "^", {KEY_W, KEY_UP}, 0.11f, 0.58f, 0.07f }, { "v", {KEY_S, KEY_DOWN}, 0.11f, 0.86f, 0.07f },
           { "<", {KEY_A}, 0.04f, 0.72f, 0.07f }, { ">", {KEY_D}, 0.18f, 0.72f, 0.07f },
           { "OK", {KEY_ENTER}, 0.92f, 0.84f, 0.08f }, { "START", {KEY_SPACE}, 0.92f, 0.60f, 0.07f },
           { "MAP", {KEY_M}, 0.82f, 0.72f, 0.06f } }, 5.0f, true },
};
#define GAME_COUNT ((int)(sizeof(games)/sizeof(games[0])))

//----------------------------------------------------------------------------------
// Shim state
//----------------------------------------------------------------------------------
static const GameDef *cur = NULL;
static int vw = 1280, vh = 720;
static RenderTexture2D target = { 0 };
static bool targetLoaded = false;
static bool inFrame = false;
static bool quitRequested = false;
static bool vk[512], pvk[512];
static bool btnDown[MAX_VBTN];
static bool exitDown = false, exitPrev = false;
static bool gpDown = false, gpPrev = false;
static Vector2 gpPos = { 0 }, gpPrevPos = { 0 };
static int curIdx = -1;
static Font faFont = { 0 };
#define FA_SCALE 1.1f

static bool IsNonAscii(const char *t) { if (!t) return false; for (; *t; t++) if ((unsigned char)*t >= 128) return true; return false; }
static Vector2 FaMeasure(const char *t, float size) { return MeasureTextEx(faFont, t, size*FA_SCALE, 0); }
static void FaDraw(const char *t, float x, float y, float size, Color c) { DrawTextEx(faFont, t, (Vector2){ x, y - size*0.15f }, size*FA_SCALE, 0, c); }
static void FaDrawRight(const char *t, float right, float y, float size, Color c) { FaDraw(t, right - FaMeasure(t, size).x, y, size, c); }
static void FaDrawCenter(const char *t, float cx, float y, float size, Color c) { FaDraw(t, cx - FaMeasure(t, size).x/2, y, size, c); }

static float ViewScale(void) {
    float sx = (float)GetScreenWidth()/vw, sy = (float)GetScreenHeight()/vh;
    return (sx < sy)? sx : sy;
}
static Vector2 ViewOffset(void) {
    float s = ViewScale();
    return (Vector2){ (GetScreenWidth() - vw*s)*0.5f, (GetScreenHeight() - vh*s)*0.5f };
}
static Vector2 ToVirtual(Vector2 p) {
    float s = ViewScale(); Vector2 o = ViewOffset();
    return (Vector2){ (p.x - o.x)/s, (p.y - o.y)/s };
}
static Vector2 BtnCenter(const VBtn *b) { return (Vector2){ b->x*GetScreenWidth(), b->y*GetScreenHeight() }; }
static float BtnRadius(const VBtn *b) { return b->r*GetScreenHeight(); }
static Vector2 ExitCenter(void) { return (Vector2){ GetScreenWidth() - GetScreenHeight()*0.07f, GetScreenHeight()*0.07f }; }

static void UpdateTouchControls(void)
{
    memcpy(pvk, vk, sizeof(vk));
    memset(vk, 0, sizeof(vk));
    memset(btnDown, 0, sizeof(btnDown));
    exitPrev = exitDown; exitDown = false;
    gpPrev = gpDown; gpPrevPos = gpPos; gpDown = false;

    int n = GetTouchPointCount();
    for (int i = 0; i < n; i++)
    {
        Vector2 p = GetTouchPosition(i);
        bool used = false;
        if (CheckCollisionPointCircle(p, ExitCenter(), GetScreenHeight()*0.06f)) { exitDown = true; used = true; }
        for (int b = 0; cur && b < cur->btnCount && !used; b++)
        {
            if (CheckCollisionPointCircle(p, BtnCenter(&cur->btns[b]), BtnRadius(&cur->btns[b])*1.15f))
            {
                btnDown[b] = true; used = true;
                for (int k = 0; k < MAX_KEYS_PER_BTN; k++) if (cur->btns[b].keys[k] > 0) vk[cur->btns[b].keys[k]] = true;
            }
        }
        if (!used && !gpDown) { gpDown = true; gpPos = ToVirtual(p); }
    }
    if (gpDown && !gpPrev) gpPrevPos = gpPos;   // no jump on first contact
    if (!gpDown) gpPos = gpPrevPos;             // keep last position
    if (!exitDown && exitPrev) quitRequested = true;   // released on X
}

static void DrawTouchControls(void)
{
    for (int b = 0; cur && b < cur->btnCount; b++)
    {
        const VBtn *bt = &cur->btns[b];
        Vector2 c = BtnCenter(bt); float r = BtnRadius(bt);
        DrawCircleV(c, r, Fade(btnDown[b]? SKYBLUE : DARKGRAY, btnDown[b]? 0.55f : 0.35f));
        DrawCircleLinesV(c, r, Fade(RAYWHITE, 0.6f));
        const char *lb = (curIdx >= 0 && faGames[curIdx].btn[b])? faGames[curIdx].btn[b] : bt->label;
        float fs = r*0.55f;
        while (fs > 8 && FaMeasure(lb, fs).x > r*1.7f) fs -= 1;
        FaDrawCenter(lb, c.x, c.y - fs*0.55f, fs, Fade(RAYWHITE, 0.9f));
    }
    Vector2 e = ExitCenter(); float er = GetScreenHeight()*0.045f;
    DrawCircleV(e, er, Fade(exitDown? RED : BLACK, 0.45f));
    DrawCircleLinesV(e, er, Fade(RAYWHITE, 0.6f));
    DrawLineEx((Vector2){e.x - er*0.4f, e.y - er*0.4f}, (Vector2){e.x + er*0.4f, e.y + er*0.4f}, 4, RAYWHITE);
    DrawLineEx((Vector2){e.x + er*0.4f, e.y - er*0.4f}, (Vector2){e.x - er*0.4f, e.y + er*0.4f}, 4, RAYWHITE);
}

//----------------------------------------------------------------------------------
// Shim API (called by games through shim.h macros)
//----------------------------------------------------------------------------------
void Shim_InitWindow(int width, int height, const char *title)
{
    (void)title;
    vw = (width > 0)? width : 1280; vh = (height > 0)? height : 720;
    target = LoadRenderTexture(vw, vh);
    SetTextureFilter(target.texture, (cur && cur->pointFilter)? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
    targetLoaded = true;
    quitRequested = false;
    memset(vk, 0, sizeof(vk)); memset(pvk, 0, sizeof(pvk));
    gpDown = gpPrev = false; exitDown = exitPrev = false;
}
void Shim_CloseWindow(void) { if (targetLoaded) { UnloadRenderTexture(target); targetLoaded = false; } }
bool Shim_WindowShouldClose(void) { return quitRequested || IsKeyPressed(KEY_BACK) || WindowShouldClose(); }
int Shim_GetScreenWidth(void) { return vw; }
int Shim_GetScreenHeight(void) { return vh; }

void Shim_BeginDrawing(void)
{
    BeginDrawing();
    BeginTextureMode(target);
    inFrame = true;
}
void Shim_EndDrawing(void)
{
    EndTextureMode();
    inFrame = false;
    ClearBackground(BLACK);
    float s = ViewScale(); Vector2 o = ViewOffset();
    DrawTexturePro(target.texture, (Rectangle){ 0, 0, (float)vw, (float)-vh },
                   (Rectangle){ o.x, o.y, vw*s, vh*s }, (Vector2){ 0, 0 }, 0.0f, WHITE);
    DrawTouchControls();
    EndDrawing();
    UpdateTouchControls();
}
void Shim_BeginTextureMode(RenderTexture2D t) { if (inFrame) EndTextureMode(); BeginTextureMode(t); }
void Shim_EndTextureMode(void) { EndTextureMode(); if (inFrame) BeginTextureMode(target); }

bool Shim_IsKeyDown(int key) { return IsKeyDown(key) || (key >= 0 && key < 512 && vk[key]); }
bool Shim_IsKeyPressed(int key) { return IsKeyPressed(key) || (key >= 0 && key < 512 && vk[key] && !pvk[key]); }
bool Shim_IsKeyReleased(int key) { return IsKeyReleased(key) || (key >= 0 && key < 512 && !vk[key] && pvk[key]); }
bool Shim_IsKeyUp(int key) { return !Shim_IsKeyDown(key); }

Vector2 Shim_GetMousePosition(void) { return gpPos; }
int Shim_GetMouseX(void) { return (int)gpPos.x; }
int Shim_GetMouseY(void) { return (int)gpPos.y; }
Vector2 Shim_GetMouseDelta(void)
{
    if (!(gpDown && gpPrev)) return (Vector2){ 0, 0 };
    float k = (cur && cur->lookScale > 0)? cur->lookScale : 1.0f;
    return (Vector2){ (gpPos.x - gpPrevPos.x)*k, (gpPos.y - gpPrevPos.y)*k };
}
bool Shim_IsMouseButtonDown(int b) { return (b == 0) && gpDown; }
bool Shim_IsMouseButtonPressed(int b) { return (b == 0) && gpDown && !gpPrev; }
bool Shim_IsMouseButtonReleased(int b) { return (b == 0) && !gpDown && gpPrev; }
bool Shim_IsMouseButtonUp(int b) { return !Shim_IsMouseButtonDown(b); }
Vector2 Shim_GetTouchPosition(int i) { return ToVirtual(GetTouchPosition(i)); }
int Shim_GetTouchX(void) { return (int)Shim_GetTouchPosition(0).x; }
int Shim_GetTouchY(void) { return (int)Shim_GetTouchPosition(0).y; }

void Shim_InitAudioDevice(void) { if (!IsAudioDeviceReady()) InitAudioDevice(); }
void Shim_CloseAudioDevice(void) { }
void Shim_SetConfigFlags(unsigned int f) { (void)f; }
void Shim_SetWindowSize(int w, int h) { (void)w; (void)h; }
void Shim_SetWindowPosition(int x, int y) { (void)x; (void)y; }
void Shim_SetWindowState(unsigned int f) { (void)f; }
Vector2 Shim_GetWindowPosition(void) { return (Vector2){ 0, 0 }; }
void Shim_DisableCursor(void) { }
void Shim_EnableCursor(void) { }
void Shim_HideCursor(void) { }
void Shim_ShowCursor(void) { }
void Shim_ToggleFullscreen(void) { }
void Shim_SetExitKey(int k) { (void)k; }
void Shim_SetWindowTitle(const char *t) { (void)t; }

void Shim_DrawText(const char *t, int x, int y, int size, Color c)
{
    if (IsNonAscii(t)) FaDraw(t, (float)x, (float)y, (float)size, c); else DrawText(t, x, y, size, c);
}
void Shim_DrawTextEx(Font f, const char *t, Vector2 p, float size, float spacing, Color c)
{
    if (IsNonAscii(t)) FaDraw(t, p.x, p.y, size, c); else DrawTextEx(f, t, p, size, spacing, c);
}
int Shim_MeasureText(const char *t, int size) { return IsNonAscii(t)? (int)FaMeasure(t, (float)size).x : MeasureText(t, size); }
Vector2 Shim_MeasureTextEx(Font f, const char *t, float size, float spacing)
{
    if (IsNonAscii(t)) { Vector2 m = FaMeasure(t, size); m.y = size; return m; }
    return MeasureTextEx(f, t, size, spacing);
}

//----------------------------------------------------------------------------------
// Launcher
//----------------------------------------------------------------------------------
// Persian help screen shown before each game. Returns true = play, false = back to menu.
static bool ShowHelp(int idx)
{
    const FaGame *fg = &faGames[idx];
    bool wasDown = true;     // ignore the tap that opened this screen
    float t = 0;
    while (!WindowShouldClose())
    {
        t += GetFrameTime();
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        float u = sh/720.0f, m = 40*u, right = sw - m;
        Rectangle play = { m, sh - 120*u, 300*u, 90*u };
        Rectangle back = { m + 330*u, sh - 120*u, 220*u, 90*u };
        bool down = GetTouchPointCount() > 0;
        Vector2 tp = GetTouchPosition(0);
        static Vector2 lastTp;
        if (down) lastTp = tp;
        if (IsKeyPressed(KEY_BACK)) return false;
        if (!down && wasDown && t > 0.3f)
        {
            if (CheckCollisionPointRec(lastTp, play)) return true;
            if (CheckCollisionPointRec(lastTp, back)) return false;
        }
        wasDown = down;

        BeginDrawing();
        ClearBackground((Color){ 24, 24, 32, 255 });
        float y = 30*u;
        FaDrawRight(fg->title, right, y, 58*u, RAYWHITE); y += 78*u;
        FaDrawRight(fg->jam, right, y, 26*u, (Color){ 255, 190, 70, 255 }); y += 52*u;
        FaDrawRight(FA_HELP_ABOUT, right, y, 32*u, SKYBLUE); y += 46*u;
        for (int i = 0; i < 8 && fg->desc[i]; i++) { FaDrawRight(fg->desc[i], right, y, 26*u, LIGHTGRAY); y += 36*u; }
        y += 14*u;
        FaDrawRight(FA_HELP_CTRL, right, y, 32*u, SKYBLUE); y += 46*u;
        for (int i = 0; i < 8 && fg->ctrl[i]; i++) { FaDrawRight(fg->ctrl[i], right, y, 26*u, RAYWHITE); y += 36*u; }
        DrawRectangleRounded(play, 0.3f, 8, (Color){ 40, 160, 90, 255 });
        FaDrawCenter(FA_HELP_PLAY, play.x + play.width/2, play.y + 18*u, 38*u, RAYWHITE);
        DrawRectangleRounded(back, 0.3f, 8, (Color){ 70, 70, 90, 255 });
        FaDrawCenter(FA_HELP_BACK, back.x + back.width/2, back.y + 22*u, 32*u, RAYWHITE);
        EndDrawing();
    }
    return false;
}

static void RunGame(int idx)
{
    if (!ShowHelp(idx)) return;
    char lib[96];
    snprintf(lib, sizeof(lib), "libgame_%s.so", games[idx].id);
    void *h = dlopen(lib, RTLD_NOW | RTLD_LOCAL);
    if (!h) { TraceLog(LOG_ERROR, "dlopen %s failed: %s", lib, dlerror()); return; }
    int (*gm)(void) = (int (*)(void))dlsym(h, "game_main");
    if (gm)
    {
        cur = &games[idx]; curIdx = idx;
        gm();
        cur = NULL; curIdx = -1;
        if (targetLoaded) Shim_CloseWindow();
    }
    dlclose(h);
    SetTargetFPS(60);
}

int main(void)
{
    InitWindow(0, 0, "raylib Games Collection");
    InitAudioDevice();
    SetTargetFPS(60);

    faFont = LoadFontEx("fonts/Vazirmatn-Bold.ttf", 64, (int *)faCodepoints, FA_CODEPOINT_COUNT);
    GenTextureMipmaps(&faFont.texture);
    SetTextureFilter(faFont.texture, TEXTURE_FILTER_TRILINEAR);

    Texture2D thumbs[GAME_COUNT];
    for (int i = 0; i < GAME_COUNT; i++)
    {
        thumbs[i] = LoadTexture(TextFormat("thumbs/%s.png", games[i].id));
        SetTextureFilter(thumbs[i], TEXTURE_FILTER_BILINEAR);
    }

    float scroll = 0.0f, scrollVel = 0.0f;
    bool dragging = false; float dragStartY = 0, lastX = 0, lastY = 0, dragDist = 0;
    float t = 0;

    while (!WindowShouldClose())
    {
        t += GetFrameTime();
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        float u = sh/720.0f;                   // UI unit
        int cols = (sw > sh)? 3 : 2;
        float pad = 24*u, header = 150*u;
        float cardW = (sw - pad*(cols + 1))/cols;
        float cardH = cardW*9.0f/16.0f + 90*u;
        int rows = (GAME_COUNT + cols - 1)/cols;
        float contentH = header + rows*(cardH + pad) + pad;
        float maxScroll = (contentH > sh)? contentH - sh : 0;

        // Input: drag to scroll, tap to launch
        int tapped = -1;
        if (GetTouchPointCount() > 0)
        {
            float y = GetTouchPosition(0).y; lastX = GetTouchPosition(0).x;
            if (!dragging) { dragging = true; dragStartY = y; lastY = y; dragDist = 0; scrollVel = 0; }
            else { scroll -= (y - lastY); scrollVel = -(y - lastY); dragDist += fabsf(y - lastY); lastY = y; }
        }
        else if (dragging)
        {
            dragging = false;
            if (dragDist < 18*u)
            {
                for (int i = 0; i < GAME_COUNT; i++)
                {
                    int c = i%cols, r = i/cols;
                    Rectangle rc = { pad + c*(cardW + pad), header + r*(cardH + pad) - scroll, cardW, cardH };
                    if (CheckCollisionPointRec((Vector2){ lastX, lastY }, rc)) tapped = i;
                }
            }
        }
        else { scroll += scrollVel; scrollVel *= 0.92f; }
        if (scroll < 0) scroll = 0;
        if (scroll > maxScroll) scroll = maxScroll;

        BeginDrawing();
            ClearBackground((Color){ 24, 24, 32, 255 });
            for (int i = 0; i < GAME_COUNT; i++)
            {
                int c = i%cols, r = i/cols;
                Rectangle rc = { pad + c*(cardW + pad), header + r*(cardH + pad) - scroll, cardW, cardH };
                if (rc.y > sh || rc.y + rc.height < 0) continue;
                DrawRectangleRounded(rc, 0.06f, 8, (Color){ 44, 44, 58, 255 });
                Rectangle img = { rc.x + 10*u, rc.y + 10*u, rc.width - 20*u, (rc.width - 20*u)*9.0f/16.0f };
                if (thumbs[i].id > 0)
                    DrawTexturePro(thumbs[i], (Rectangle){ 0, 0, (float)thumbs[i].width, (float)thumbs[i].height }, img, (Vector2){0}, 0, WHITE);
                else DrawRectangleRec(img, DARKGRAY);
                FaDrawRight(faGames[i].title, rc.x + rc.width - 14*u, img.y + img.height + 10*u, 30*u, RAYWHITE);
                FaDrawRight(faGames[i].jam, rc.x + rc.width - 14*u, img.y + img.height + 50*u, 22*u, (Color){ 255, 190, 70, 255 });
            }
            // Header
            DrawRectangle(0, 0, sw, (int)(header - 10*u), (Color){ 24, 24, 32, 240 });
            FaDrawRight(FA_APP_TITLE, sw - pad, 22*u, 56*u, RAYWHITE);
            FaDrawRight(FA_APP_SUB, sw - pad, 92*u, 24*u, LIGHTGRAY);
        EndDrawing();

        if (tapped >= 0) RunGame(tapped);
    }

    for (int i = 0; i < GAME_COUNT; i++) UnloadTexture(thumbs[i]);
    UnloadFont(faFont);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
