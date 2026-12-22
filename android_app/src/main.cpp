#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include <cstdio>

enum CamMode { CAM_CHASE = 0, CAM_CLOSE, CAM_HOOD, CAM_SIDE, CAM_DRONE };
static const char* CAM_NAMES[5] = { "Chase", "Close", "Hood", "Side", "Drone" };

int main() {
    InitWindow(1280, 720, "THE M.Kz Studio - SF Vice City 3D");
    SetTargetFPS(60);

    // 1. Unskippable THE M.Kz Studio Intro (5 seconds)
    float introTimer = 0.0f;
    const float INTRO_DUR = 5.0f;

    // 2. Real-life slow 24h cycle (30 real min = 24h, starts at 16:30)
    float dayHours = 16.5f;
    const float DAY_SECONDS = 1800.0f;

    // 3. Player & Vehicle state
    bool inCar = false;
    bool phoneOpen = false;
    int camMode = CAM_CHASE;
    int carCode = 1002;
    Color carColor = GOLD;

    Vector3 playerPos = { 13.5f, 0.0f, 18.0f };
    float playerYaw = 0.0f;
    float walkPhase = 0.0f;

    Vector3 carPos = { 6.5f, 0.0f, 14.0f };
    float carYaw = PI;
    float carSpeed = 0.0f;
    float carSteer = 0.0f;

    Camera3D cam = { 0 };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 58.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // Intro screen (no skip button)
        if (introTimer < INTRO_DUR) {
            introTimer += dt;
            float pct = fminf(1.0f, introTimer / INTRO_DUR);
            BeginDrawing();
            ClearBackground((Color){ 8, 12, 22, 255 });
            DrawText("THE M.Kz STUDIO", 370, 260, 56, GOLD);
            DrawText("SF VICE CITY  3D  (PURE C++)", 435, 330, 24, RAYWHITE);
            DrawRectangle(390, 400, 500, 18, (Color){ 30, 41, 59, 255 });
            DrawRectangle(390, 400, (int)(500 * pct), 18, GOLD);
            DrawText(TextFormat("Loading %d%%", (int)(pct * 100)), 585, 430, 22, LIGHTGRAY);
            EndDrawing();
            continue;
        }

        // Slow automatic 24h cycle
        dayHours = fmodf(dayHours + (dt * 24.0f / DAY_SECONDS), 24.0f);
        Color sky = (dayHours >= 17.0f && dayHours < 19.3f) ? (Color){ 214, 112, 74, 255 } :
                    (dayHours >= 7.0f && dayHours < 17.0f)  ? (Color){ 116, 185, 255, 255 } :
                                                              (Color){ 14, 20, 38, 255 };

        // Touch / Keyboard Controls
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();
        bool left = IsKeyDown(KEY_A), right = IsKeyDown(KEY_D);
        bool up = IsKeyDown(KEY_W), down = IsKeyDown(KEY_S);
        bool boost = IsKeyDown(KEY_LEFT_SHIFT);

        Rectangle btnCar   = { (float)sw - 160, (float)sh - 250, 140, 52 };
        Rectangle btnCam   = { (float)sw - 160, (float)sh - 188, 140, 52 };
        Rectangle btnPhone = { (float)sw - 160, (float)sh - 126, 140, 52 };
        Rectangle btnLeft  = { 24, (float)sh - 96, 86, 72 };
        Rectangle btnRight = { 122, (float)sh - 96, 86, 72 };
        Rectangle btnBrake = { (float)sw - 208, (float)sh - 96, 86, 72 };
        Rectangle btnGas   = { (float)sw - 110, (float)sh - 96, 86, 72 };

        for (int i = 0; i < GetTouchPointCount(); i++) {
            Vector2 tp = GetTouchPosition(i);
            if (CheckCollisionPointRec(tp, btnLeft))  left = true;
            if (CheckCollisionPointRec(tp, btnRight)) right = true;
            if (CheckCollisionPointRec(tp, btnBrake)) down = true;
            if (CheckCollisionPointRec(tp, btnGas))   up = true;
        }

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            Vector2 mp = GetMousePosition();
            if (CheckCollisionPointRec(mp, btnCar)) {
                if (!inCar && Vector3Distance(playerPos, carPos) < 8.0f) {
                    inCar = true; phoneOpen = false;
                } else if (inCar) {
                    inCar = false;
                    playerPos = Vector3Add(carPos, { 2.8f, 0.0f, 0.0f });
                }
            } else if (CheckCollisionPointRec(mp, btnCam)) {
                camMode = (camMode + 1) % 5; // One-tap camera cycle
            } else if (CheckCollisionPointRec(mp, btnPhone) && !inCar) {
                phoneOpen = !phoneOpen; // Phone locked while driving!
            }
        }

        // Character & Car Physics
        if (!inCar) {
            if (left)  playerYaw += 2.6f * dt;
            if (right) playerYaw -= 2.6f * dt;
            float spd = (up ? 1.0f : (down ? -1.0f : 0.0f)) * (boost ? 9.0f : 4.5f);
            playerPos.x += sinf(playerYaw) * spd * dt;
            playerPos.z += cosf(playerYaw) * spd * dt;
            if (fabsf(spd) > 0.2f) walkPhase += dt * (boost ? 11.0f : 7.0f);
        } else {
            if (up)        carSpeed += 18.0f * dt;
            else if (down) carSpeed -= (carSpeed > 1.0f ? 28.0f : 12.0f) * dt;
            else           carSpeed *= powf(0.32f, dt);
            carSpeed = Clamp(carSpeed, -14.0f, 58.0f);

            float targetSteer = (left ? 0.5f : 0.0f) - (right ? 0.5f : 0.0f);
            carSteer += (targetSteer - carSteer) * fminf(1.0f, dt * 8.0f);
            float dirFactor = (carSpeed >= 0 ? 1.0f : -1.0f) * fminf(1.0f, fabsf(carSpeed) / 7.0f);
            carYaw += carSteer * dirFactor * 2.8f * dt;
            carPos.x = Clamp(carPos.x + sinf(carYaw) * carSpeed * dt, -11.0f, 11.0f);
            carPos.z = Clamp(carPos.z + cosf(carYaw) * carSpeed * dt, -220.0f, 220.0f);
        }

        // Camera Modes
        Vector3 focus = inCar ? carPos : playerPos;
        float hdg = inCar ? carYaw : playerYaw;
        Vector3 fwd = { sinf(hdg), 0.0f, cosf(hdg) };
        if (camMode == CAM_CHASE) {
            cam.position = Vector3Add(focus, { -fwd.x * 8.5f, 3.6f, -fwd.z * 8.5f });
            cam.target = Vector3Add(focus, { 0.0f, 1.3f, 0.0f });
        } else if (camMode == CAM_CLOSE) {
            cam.position = Vector3Add(focus, { -fwd.x * 5.2f, 2.2f, -fwd.z * 5.2f });
            cam.target = Vector3Add(focus, { 0.0f, 1.2f, 0.0f });
        } else if (camMode == CAM_HOOD) {
            cam.position = Vector3Add(focus, { fwd.x * 0.8f, 1.6f, fwd.z * 0.8f });
            cam.target = Vector3Add(cam.position, Vector3Scale(fwd, 18.0f));
        } else if (camMode == CAM_SIDE) {
            cam.position = Vector3Add(focus, { cosf(hdg) * 6.5f, 2.2f, -sinf(hdg) * 6.5f });
            cam.target = Vector3Add(focus, { 0.0f, 1.2f, 0.0f });
        } else {
            cam.position = Vector3Add(focus, { 0.0f, 26.0f, 8.0f });
            cam.target = focus;
        }

        // Draw 3D World
        BeginDrawing();
        ClearBackground(sky);
        BeginMode3D(cam);
            DrawPlane({ 0, 0, 0 }, { 24, 520 }, (Color){ 45, 49, 56, 255 });      // Road
            DrawPlane({ 125, -0.2f, 0 }, { 210, 520 }, (Color){ 14, 92, 138, 255 }); // Ocean
            DrawPlane({ 26, -0.05f, 0 }, { 22, 520 }, (Color){ 198, 172, 124, 255 }); // Beach
            DrawCube({ 0, 0.02f, 0 }, 0.3f, 0.02f, 520, GOLD);                   // Center line

            // Skyscrapers & Palms
            for (int z = -200; z <= 200; z += 28) {
                float h = 28.0f + ((abs(z) * 7) % 36);
                DrawCube({ -28.0f, h / 2.0f, (float)z }, 16, h, 16, (Color){ 32, 42, 62, 255 });
                DrawCylinder({ 16.0f, 0, (float)(z + 6) }, 0.25f, 0.16f, 7.2f, 8, BROWN);
                DrawSphere({ 16.0f, 7.4f, (float)(z + 6) }, 1.9f, DARKGREEN);
            }

            // Articulated Solaria
            if (!inCar) {
                float swing = sinf(walkPhase) * 0.35f;
                DrawCube({ playerPos.x, 1.25f, playerPos.z }, 0.55f, 0.65f, 0.32f, MAROON);
                DrawSphere({ playerPos.x, 1.80f, playerPos.z }, 0.22f, BEIGE);
                DrawCube({ playerPos.x - 0.15f, 0.52f, playerPos.z + swing }, 0.18f, 0.85f, 0.20f, DARKBLUE);
                DrawCube({ playerPos.x + 0.15f, 0.52f, playerPos.z - swing }, 0.18f, 0.85f, 0.20f, DARKBLUE);
            }

            // Sculpted Player Car
            DrawCube({ carPos.x, 0.65f, carPos.z }, 2.1f, 0.62f, 4.4f, carColor);
            DrawCube({ carPos.x, 1.15f, carPos.z - 0.1f }, 1.75f, 0.44f, 2.0f, (Color){ 15, 23, 42, 255 });
            DrawCylinderEx({ carPos.x - 1.1f, 0.36f, carPos.z + 1.4f }, { carPos.x - 0.85f, 0.36f, carPos.z + 1.4f }, 0.36f, 0.36f, 12, BLACK);
            DrawCylinderEx({ carPos.x + 0.85f, 0.36f, carPos.z + 1.4f }, { carPos.x + 1.1f, 0.36f, carPos.z + 1.4f }, 0.36f, 0.36f, 12, BLACK);
            DrawCylinderEx({ carPos.x - 1.1f, 0.36f, carPos.z - 1.4f }, { carPos.x - 0.85f, 0.36f, carPos.z - 1.4f }, 0.36f, 0.36f, 12, BLACK);
            DrawCylinderEx({ carPos.x + 0.85f, 0.36f, carPos.z - 1.4f }, { carPos.x + 1.1f, 0.36f, carPos.z - 1.4f }, 0.36f, 0.36f, 12, BLACK);
        EndMode3D();

        // HUD
        int hh = (int)dayHours, mm = (int)((dayHours - hh) * 60.0f);
        DrawRectangle(14, 14, 300, 42, Fade(BLACK, 0.65f));
        DrawText(TextFormat("THE M.Kz  |  %02d:%02d  |  %s", hh, mm, CAM_NAMES[camMode]), 26, 26, 20, GOLD);

        DrawRectangleRec(btnCar, Fade(DARKGREEN, 0.88f));
        DrawText(inCar ? "EXIT CAR" : "ENTER CAR", (int)btnCar.x + 16, (int)btnCar.y + 16, 18, WHITE);
        DrawRectangleRec(btnCam, Fade(BLUE, 0.88f));
        DrawText("CAM", (int)btnCam.x + 48, (int)btnCam.y + 16, 18, WHITE);
        DrawRectangleRec(btnPhone, Fade(inCar ? DARKGRAY : DARKPURPLE, 0.88f));
        DrawText(inCar ? "LOCKED" : "PHONE", (int)btnPhone.x + 34, (int)btnPhone.y + 16, 18, WHITE);

        DrawRectangleRec(btnLeft, Fade(BLACK, 0.62f));  DrawText("<", (int)btnLeft.x + 34, (int)btnLeft.y + 20, 32, WHITE);
        DrawRectangleRec(btnRight, Fade(BLACK, 0.62f)); DrawText(">", (int)btnRight.x + 34, (int)btnRight.y + 20, 32, WHITE);
        DrawRectangleRec(btnBrake, Fade(MAROON, 0.72f));DrawText("B", (int)btnBrake.x + 34, (int)btnBrake.y + 20, 30, WHITE);
        DrawRectangleRec(btnGas, Fade(GREEN, 0.72f));   DrawText("G", (int)btnGas.x + 34, (int)btnGas.y + 20, 30, WHITE);

        if (phoneOpen && !inCar) {
            DrawRectangle(sw/2 - 150, sh/2 - 210, 300, 420, Fade((Color){ 15, 23, 42, 255 }, 0.96f));
            DrawText("SOLARIA OS PHONE", sw/2 - 102, sh/2 - 180, 22, GOLD);
            DrawText(TextFormat("Car Code: %d", carCode), sw/2 - 90, sh/2 - 120, 20, RAYWHITE);
            DrawText("Tap PHONE to close", sw/2 - 92, sh/2 + 160, 18, LIGHTGRAY);
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
