// shim.h - force-included into every game translation unit.
// Redirects window/input/drawing calls to the collection host so each
// desktop game runs inside one Android app with touch controls.
#ifndef GAME_SHIM_H
#define GAME_SHIM_H
#include <stdio.h>
#include <stdbool.h>

FILE *android_fopen(const char *fileName, const char *mode);
#define fopen(name, mode) android_fopen(name, mode)

#define main               game_main
#define InitWindow         Shim_InitWindow
#define CloseWindow        Shim_CloseWindow
#define WindowShouldClose  Shim_WindowShouldClose
#define GetScreenWidth     Shim_GetScreenWidth
#define GetScreenHeight    Shim_GetScreenHeight
#define BeginDrawing       Shim_BeginDrawing
#define EndDrawing         Shim_EndDrawing
#define BeginTextureMode   Shim_BeginTextureMode
#define EndTextureMode     Shim_EndTextureMode
#define IsKeyDown          Shim_IsKeyDown
#define IsKeyPressed       Shim_IsKeyPressed
#define IsKeyReleased      Shim_IsKeyReleased
#define IsKeyUp            Shim_IsKeyUp
#define GetMousePosition   Shim_GetMousePosition
#define GetMouseX          Shim_GetMouseX
#define GetMouseY          Shim_GetMouseY
#define GetMouseDelta      Shim_GetMouseDelta
#define IsMouseButtonDown     Shim_IsMouseButtonDown
#define IsMouseButtonPressed  Shim_IsMouseButtonPressed
#define IsMouseButtonReleased Shim_IsMouseButtonReleased
#define IsMouseButtonUp       Shim_IsMouseButtonUp
#define GetTouchPosition   Shim_GetTouchPosition
#define GetTouchX          Shim_GetTouchX
#define GetTouchY          Shim_GetTouchY
#define InitAudioDevice    Shim_InitAudioDevice
#define CloseAudioDevice   Shim_CloseAudioDevice
#define SetConfigFlags     Shim_SetConfigFlags
#define SetWindowSize      Shim_SetWindowSize
#define SetWindowPosition  Shim_SetWindowPosition
#define SetWindowState     Shim_SetWindowState
#define GetWindowPosition  Shim_GetWindowPosition
#define DisableCursor      Shim_DisableCursor
#define EnableCursor       Shim_EnableCursor
#define HideCursor         Shim_HideCursor
#define ShowCursor         Shim_ShowCursor
#define ToggleFullscreen   Shim_ToggleFullscreen
#define SetExitKey         Shim_SetExitKey
#define SetWindowTitle     Shim_SetWindowTitle
#define DrawText           Shim_DrawText
#define DrawTextEx         Shim_DrawTextEx
#define MeasureText        Shim_MeasureText
#define MeasureTextEx      Shim_MeasureTextEx
#endif
