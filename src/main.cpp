#include "game_engine.hpp"
#include "raylib.h"

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "IronArc — 240 Hz Physics Dueler");
    SetTargetFPS(144);
    SetExitKey(0); // Handle ESC manually for pause/menu transitions

    InitAudioDevice();

    ia::GameEngine engine;
    engine.init();

    while (!WindowShouldClose()) {
        engine.update(GetFrameTime());

        BeginDrawing();
        engine.render();
        EndDrawing();
    }

    engine.shutdown();
    if (IsAudioDeviceReady()) CloseAudioDevice();
    CloseWindow();
    return 0;
}
