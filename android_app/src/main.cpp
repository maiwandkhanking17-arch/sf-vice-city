#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

enum CamMode { CAM_CHASE = 0, CAM_CLOSE, CAM_HOOD, CAM_SIDE, CAM_DRONE };
static const char* CAM_NAMES[5] = { "Chase", "Close", "Hood", "Side", "Drone" };

struct TrafficCar { float x, z, speed; int dir, style; Color color; };
struct Ped { float x, z, speed; int dir; float phase; Color shirt, pants; };
struct SmokePuff { Vector3 pos; float life, size; Color col; };

static const int MAX_PUFFS = 40;
static SmokePuff puffs[MAX_PUFFS];
static int puffIdx = 0;

void SpawnPuff(Vector3 p, Color c, float sz) {
    puffs[puffIdx] = { p, 0.55f, sz, c };
    puffIdx = (puffIdx + 1) % MAX_PUFFS;
}

float HashF(int n) {
    n = (n << 13) ^ n;
    return (1.0f - ((n * (n * n * 15731 + 789221) + 1376312589) & 0x7fffffff) / 1073741824.0f);
}

Color LerpCol(Color a, Color b, float t) {
    t = Clamp(t, 0.0f, 1.0f);
    return {
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        255
    };
}

// -------- PROCEDURAL TEXTURES (REAL DETAIL IN PURE C++) --------
Texture2D MakeAsphaltTex() {
    Image img = GenImageColor(256, 256, { 42, 46, 54, 255 });
    for (int y = 0; y < 256; y++) {
        for (int x = 0; x < 256; x++) {
            int n = ((x * 73856093) ^ (y * 19349663)) & 15;
            unsigned char v = (unsigned char)(34 + n);
            // Subtle darker tire-wear tracks
            if ((x > 46 && x < 78) || (x > 178 && x < 210)) v = (unsigned char)(v > 8 ? v - 8 : v);
            ImageDrawPixel(&img, x, y, { v, (unsigned char)(v + 2), (unsigned char)(v + 5), 255 });
        }
    }
    // Crisp road edges + double yellow center + dashed lane lines
    ImageDrawRectangle(&img, 4, 0, 5, 256, { 225, 228, 232, 255 });
    ImageDrawRectangle(&img, 247, 0, 5, 256, { 225, 228, 232, 255 });
    ImageDrawRectangle(&img, 123, 0, 3, 256, { 245, 182, 42, 255 });
    ImageDrawRectangle(&img, 130, 0, 3, 256, { 245, 182, 42, 255 });
    for (int y = 0; y < 256; y += 64) {
        ImageDrawRectangle(&img, 64, y + 6, 3, 30, RAYWHITE);
        ImageDrawRectangle(&img, 190, y + 6, 3, 30, RAYWHITE);
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

Texture2D MakeBuildingTex(Color base, Color winLit, Color winDark) {
    Image img = GenImageColor(256, 256, base);
    for (int y = 8; y < 248; y += 16) {
        for (int x = 8; x < 248; x += 18) {
            float h = HashF(x * 13 + y * 31);
            Color c = (h > 0.25f) ? winLit : winDark;
            ImageDrawRectangle(&img, x, y, 12, 10, c);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

Texture2D MakeSandTex() {
    Image img = GenImageColor(128, 128, { 202, 174, 124, 255 });
    for (int y = 0; y < 128; y++) {
        for (int x = 0; x < 128; x++) {
            int n = (((x * 919) ^ (y * 373)) & 15) - 7;
            ImageDrawPixel(&img, x, y, {
                (unsigned char)Clamp(202 + n, 0, 255),
                (unsigned char)Clamp(174 + n, 0, 255),
                (unsigned char)Clamp(124 + n, 0, 255), 255
            });
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

Texture2D MakeOceanTex() {
    Image img = GenImageColor(128, 128, { 12, 92, 148, 255 });
    for (int y = 0; y < 128; y++) {
        int wave = (int)(sinf(y * 0.22f) * 14);
        for (int x = 0; x < 128; x++) {
            int s = (int)(cosf((x + y) * 0.18f) * 10);
            ImageDrawPixel(&img, x, y, {
                (unsigned char)Clamp(12 + wave / 2 + s / 2, 0, 255),
                (unsigned char)Clamp(96 + wave + s, 0, 255),
                (unsigned char)Clamp(156 + wave + s, 0, 255), 255
            });
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

// -------- REALISTIC FAN-FROND PALM TREE --------
void DrawPalmTree(Vector3 base, float sway) {
    // Tapered segmented trunk
    DrawCylinder(base, 0.30f, 0.22f, 3.8f, 8, { 104, 72, 46, 255 });
    DrawCylinder({ base.x + sway * 0.3f, base.y + 3.8f, base.z }, 0.22f, 0.14f, 4.0f, 8, { 118, 82, 54, 255 });
    Vector3 top = { base.x + sway * 0.6f, base.y + 7.7f, base.z };
    // 7 angled palm fronds
    for (int i = 0; i < 7; i++) {
        rlPushMatrix();
        rlTranslatef(top.x, top.y, top.z);
        rlRotatef(i * (360.0f / 7.0f), 0, 1, 0);
        rlRotatef(24.0f + (i % 2) * 10.0f, 1, 0, 0);
        DrawCube({ 0, 0, 1.4f }, 0.55f, 0.08f, 2.8f, (i % 2 == 0) ? (Color){ 40, 128, 48, 255 } : (Color){ 52, 148, 56, 255 });
        rlRotatef(18.0f, 1, 0, 0);
        DrawCube({ 0, -0.35f, 2.65f }, 0.38f, 0.06f, 1.5f, { 34, 110, 42, 255 });
        rlPopMatrix();
    }
}

// -------- ARTICULATED CHARACTER --------
void DrawPerson(Vector3 pos, float yaw, float phase, bool moving, bool running,
                Color jacket, Color pants, Color skin, Color hair) {
    float s = moving ? sinf(phase) : sinf(phase * 0.4f) * 0.04f;
    float amp = moving ? (running ? 0.85f : 0.48f) : 0.0f;
    float bob = moving ? fabsf(sinf(phase)) * (running ? 0.08f : 0.04f) : sinf(phase * 0.4f) * 0.015f;
    float lean = (moving && running) ? 14.0f : (moving ? 5.0f : 0.0f);

    rlPushMatrix();
    rlTranslatef(pos.x, pos.y + bob, pos.z);
    rlRotatef(yaw * RAD2DEG, 0, 1, 0);
    DrawCylinder({ 0, 0.02f, 0 }, 0.42f, 0.42f, 0.01f, 12, Fade(BLACK, 0.38f));

    for (int side = -1; side <= 1; side += 2) {
        rlPushMatrix();
        rlTranslatef(side * 0.13f, 0.88f, 0);
        rlRotatef(side * s * amp * 48.0f, 1, 0, 0);
        DrawCube({ 0, -0.22f, 0 }, 0.16f, 0.44f, 0.17f, pants);
        DrawCube({ 0, -0.60f, 0 }, 0.14f, 0.40f, 0.15f, pants);
        DrawCube({ 0, -0.82f, 0.06f }, 0.15f, 0.10f, 0.27f, DARKGRAY);
        DrawCube({ 0, -0.86f, 0.06f }, 0.16f, 0.04f, 0.28f, RAYWHITE);
        rlPopMatrix();
    }

    DrawCube({ 0, 0.92f, 0 }, 0.42f, 0.16f, 0.24f, pants);
    DrawCube({ 0, 0.98f, 0 }, 0.43f, 0.05f, 0.25f, BLACK);

    rlPushMatrix();
    rlTranslatef(0, 1.00f, 0);
    rlRotatef(lean, 1, 0, 0);
    DrawCube({ 0, 0.28f, 0 }, 0.48f, 0.54f, 0.27f, jacket);
    DrawCube({ 0, 0.28f, 0.13f }, 0.16f, 0.48f, 0.04f, RAYWHITE);
    DrawSphere({ -0.26f, 0.50f, 0 }, 0.10f, jacket);
    DrawSphere({  0.26f, 0.50f, 0 }, 0.10f, jacket);

    for (int side = -1; side <= 1; side += 2) {
        rlPushMatrix();
        rlTranslatef(side * 0.29f, 0.50f, 0);
        rlRotatef(-side * s * amp * 42.0f, 1, 0, 0);
        DrawCube({ 0, -0.15f, 0 }, 0.13f, 0.30f, 0.13f, jacket);
        DrawCube({ 0, -0.40f, 0.03f }, 0.11f, 0.26f, 0.11f, jacket);
        DrawSphere({ 0, -0.55f, 0.04f }, 0.055f, skin);
        rlPopMatrix();
    }
    DrawCylinder({ 0, 0.55f, 0 }, 0.07f, 0.08f, 0.12f, 8, skin);
    DrawSphere({ 0, 0.77f, 0 }, 0.165f, skin);
    DrawSphere({ 0, 0.82f, -0.02f }, 0.17f, hair);
    DrawCube({ 0, 0.76f, -0.12f }, 0.24f, 0.18f, 0.10f, hair);
    DrawSphere({ -0.055f, 0.78f, 0.145f }, 0.022f, BLACK);
    DrawSphere({  0.055f, 0.78f, 0.145f }, 0.022f, BLACK);
    rlPopMatrix();
    rlPopMatrix();
}

// -------- SCULPTED MULTI-PART VEHICLE --------
void DrawVehicle3D(Vector3 pos, float yaw, float rollDeg, float pitchDeg,
                   float steerDeg, float wheelSpin, Color bodyCol,
                   int style, bool braking, bool nightOn, bool flashPolice) {
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(yaw * RAD2DEG, 0, 1, 0);
    DrawCube({ 0, 0.025f, 0 }, 2.38f, 0.02f, 4.78f, Fade(BLACK, 0.45f));

    rlPushMatrix();
    rlRotatef(rollDeg, 0, 0, 1);
    rlRotatef(pitchDeg, 1, 0, 0);

    Color darkTrim = { 18, 22, 30, 255 };
    Color glassCol = { 14, 34, 58, 228 };
    float bodyH = (style == 1) ? 0.82f : 0.48f;
    float bodyY = (style == 1) ? 0.78f : 0.56f;

    DrawCube({ 0, bodyY, 0 }, 2.08f, bodyH, 4.45f, bodyCol);
    DrawCube({ 0, 0.34f, 2.24f }, 2.16f, 0.09f, 0.44f, darkTrim);
    DrawCube({ 0, 0.34f, -2.24f }, 2.12f, 0.12f, 0.34f, darkTrim);
    DrawCube({ -1.06f, 0.35f, 0 }, 0.10f, 0.10f, 2.85f, darkTrim);
    DrawCube({  1.06f, 0.35f, 0 }, 0.10f, 0.10f, 2.85f, darkTrim);
    DrawCube({ 0, bodyY + 0.14f, 1.48f }, 1.96f, 0.24f, 1.45f, bodyCol);

    if (style == 1) {
        DrawCube({ 0, 1.38f, -0.20f }, 1.88f, 0.52f, 2.75f, glassCol);
        DrawCube({ 0, 1.66f, -0.20f }, 1.84f, 0.10f, 2.65f, bodyCol);
    } else {
        DrawCube({ 0, 0.99f, 0.02f }, 1.78f, 0.36f, 1.88f, glassCol);
        DrawCube({ 0, 1.19f, -0.05f }, 1.68f, 0.08f, 1.25f, bodyCol);
        DrawCube({ -1.12f, 0.92f, 0.65f }, 0.24f, 0.10f, 0.16f, bodyCol);
        DrawCube({  1.12f, 0.92f, 0.65f }, 0.24f, 0.10f, 0.16f, bodyCol);
        DrawCube({ 0, 1.06f, -2.08f }, 2.18f, 0.07f, 0.42f, darkTrim);
        DrawCube({ -0.58f, 0.90f, -2.04f }, 0.08f, 0.28f, 0.20f, darkTrim);
        DrawCube({  0.58f, 0.90f, -2.04f }, 0.08f, 0.28f, 0.20f, darkTrim);
    }

    DrawCube({ -0.68f, 0.58f, 2.24f }, 0.42f, 0.12f, 0.08f, RAYWHITE);
    DrawCube({  0.68f, 0.58f, 2.24f }, 0.42f, 0.12f, 0.08f, RAYWHITE);
    if (nightOn) {
        DrawCube({ -0.68f, 0.04f, 6.2f }, 1.35f, 0.02f, 7.6f, Fade((Color){ 255, 244, 200, 255 }, 0.28f));
        DrawCube({  0.68f, 0.04f, 6.2f }, 1.35f, 0.02f, 7.6f, Fade((Color){ 255, 244, 200, 255 }, 0.28f));
    }
    DrawCube({ 0, 0.62f, -2.24f }, 1.88f, 0.12f, 0.08f, braking ? (Color){ 255, 25, 25, 255 } : (Color){ 160, 20, 20, 255 });
    DrawCylinderEx({ -0.45f, 0.34f, -2.25f }, { -0.45f, 0.34f, -2.42f }, 0.08f, 0.08f, 8, LIGHTGRAY);
    DrawCylinderEx({  0.45f, 0.34f, -2.25f }, {  0.45f, 0.34f, -2.42f }, 0.08f, 0.08f, 8, LIGHTGRAY);

    if (style == 2) {
        DrawCube({ -0.32f, 1.30f, -0.05f }, 0.48f, 0.13f, 0.22f, flashPolice ? RED : MAROON);
        DrawCube({  0.32f, 1.30f, -0.05f }, 0.48f, 0.13f, 0.22f, !flashPolice ? BLUE : DARKBLUE);
    }
    rlPopMatrix();

    float wRad = (style == 1) ? 0.43f : 0.36f;
    for (int f = 0; f < 2; f++) {
        float wz = (f == 0) ? 1.44f : -1.44f;
        for (int side = -1; side <= 1; side += 2) {
            rlPushMatrix();
            rlTranslatef(side * 1.06f, wRad, wz);
            if (f == 0) rlRotatef(steerDeg, 0, 1, 0);
            rlRotatef(wheelSpin, 1, 0, 0);
            DrawCylinderEx({ -0.15f, 0, 0 }, { 0.15f, 0, 0 }, wRad, wRad, 14, { 18, 20, 24, 255 });
            DrawCylinderEx({ -0.17f, 0, 0 }, { 0.17f, 0, 0 }, wRad * 0.64f, wRad * 0.64f, 12, LIGHTGRAY);
            DrawCylinderEx({ -0.18f, 0, 0 }, { 0.18f, 0, 0 }, wRad * 0.22f, wRad * 0.22f, 8, RED);
            rlPopMatrix();
        }
    }
    rlPopMatrix();
}

// -------- VECTOR CAR DOOR ICON (NO TEXT) --------
void DrawCarDoorButton(Rectangle r, bool inCar) {
    Color bg = inCar ? Fade((Color){ 220, 38, 38, 255 }, 0.90f)
                     : Fade((Color){ 16, 185, 129, 255 }, 0.90f);
    DrawRectangleRounded(r, 0.28f, 8, bg);
    DrawRectangleRoundedLinesEx(r, 0.28f, 8, 2.0f, Fade(WHITE, 0.78f));
    float cx = r.x + r.width * 0.5f, cy = r.y + r.height * 0.5f;
    DrawLineEx({ cx - 18, cy + 16 }, { cx + 18, cy + 16 }, 3.0f, WHITE);
    DrawLineEx({ cx - 18, cy + 16 }, { cx - 18, cy - 2 }, 3.0f, WHITE);
    DrawLineEx({ cx - 18, cy - 2 },  { cx - 6,  cy - 18 }, 3.0f, WHITE);
    DrawLineEx({ cx - 6,  cy - 18 }, { cx + 18, cy - 18 }, 3.0f, WHITE);
    DrawLineEx({ cx + 18, cy - 18 }, { cx + 18, cy + 16 }, 3.0f, WHITE);
    DrawLineEx({ cx - 16, cy - 1 },  { cx + 17, cy - 1 }, 2.2f, WHITE);
    DrawRectangle((int)(cx + 5), (int)(cy + 4), 10, 4, WHITE);
}

int main() {
    InitWindow(1280, 720, "THE M.Kz Studio - SF Vice City 3D");
    SetTargetFPS(60);

    // Build real procedural GPU textures & models once
    Texture2D texRoad  = MakeAsphaltTex();
    Texture2D texSand  = MakeSandTex();
    Texture2D texOcean = MakeOceanTex();
    Texture2D texBldg1 = MakeBuildingTex({ 30, 40, 56, 255 }, { 160, 215, 250, 255 }, { 20, 28, 42, 255 });
    Texture2D texBldg2 = MakeBuildingTex({ 38, 44, 60, 255 }, { 255, 224, 150, 255 }, { 22, 30, 44, 255 });

    Model roadMod  = LoadModelFromMesh(GenMeshPlane(24.0f, 36.0f, 1, 1));
    SetMaterialTexture(&roadMod.materials[0], MATERIAL_MAP_DIFFUSE, texRoad);
    Model sandMod  = LoadModelFromMesh(GenMeshPlane(28.0f, 36.0f, 1, 1));
    SetMaterialTexture(&sandMod.materials[0], MATERIAL_MAP_DIFFUSE, texSand);
    Model oceanMod = LoadModelFromMesh(GenMeshPlane(260.0f, 36.0f, 1, 1));
    SetMaterialTexture(&oceanMod.materials[0], MATERIAL_MAP_DIFFUSE, texOcean);
    Model bldgMod1 = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    SetMaterialTexture(&bldgMod1.materials[0], MATERIAL_MAP_DIFFUSE, texBldg1);
    Model bldgMod2 = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    SetMaterialTexture(&bldgMod2.materials[0], MATERIAL_MAP_DIFFUSE, texBldg2);

    float introTimer = 0.0f;
    const float INTRO_DUR = 5.0f;
    float dayHours = 16.5f;
    const float DAY_SECONDS = 1800.0f;
    const float WORLD_HALF = 50000.0f; // 100 km x 100 km

    bool inCar = false, phoneOpen = false;
    int camMode = CAM_CHASE, carCode = 1002, carStyle = 0;
    Color carColor = { 217, 155, 38, 255 };
    const char* carName = "Bugatti Hyper GT";

    Vector3 playerPos = { 13.8f, 0.24f, 18.0f };
    float playerYaw = PI, walkPhase = 0.0f;
    Vector3 carPos = { 6.5f, 0.0f, 14.0f };
    float carYaw = PI, carSpeed = 0.0f, carSteer = 0.0f, wheelSpin = 0.0f, carRoll = 0.0f, carPitch = 0.0f;

    TrafficCar traffic[5] = {
        {  2.8f, -35.0f, 15.0f, -1, 0, { 30, 41, 59, 255 } },
        { -3.4f,  28.0f, 12.0f,  1, 1, { 210, 40, 40, 255 } },
        { -8.2f, -68.0f, 19.0f,  1, 2, { 22, 42, 92, 255 } },
        {  8.4f,  85.0f, 14.0f, -1, 0, { 240, 240, 245, 255 } },
        { -3.4f, -125.0f,13.0f,  1, 1, { 16, 130, 90, 255 } }
    };
    Ped peds[6] = {
        {  14.4f,  -8.0f, 1.9f,  1, 0.0f, SKYBLUE, DARKBLUE },
        { -13.6f,  16.0f, 2.1f, -1, 1.2f, ORANGE, BLACK },
        {  15.2f,  46.0f, 1.8f, -1, 2.4f, PINK, DARKGRAY },
        { -14.2f, -42.0f, 2.0f,  1, 3.1f, LIME, DARKBROWN },
        {  14.0f,  88.0f, 2.2f, -1, 0.7f, PURPLE, BLACK },
        { -13.8f,  72.0f, 1.9f,  1, 1.8f, YELLOW, DARKBLUE }
    };

    Camera3D cam = { 0 };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 58.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    float doorCooldown = 0, camCooldown = 0, phoneCooldown = 0, puffTimer = 0, toastTimer = 0;
    const char* toastMsg = "";

    while (!WindowShouldClose()) {
        float dt = fminf(0.05f, GetFrameTime());
        float tNow = (float)GetTime();
        int sw = GetScreenWidth(), sh = GetScreenHeight();

        // Unskippable Studio Splash
        if (introTimer < INTRO_DUR) {
            introTimer += dt;
            float pct = fminf(1.0f, introTimer / INTRO_DUR);
            BeginDrawing();
            ClearBackground({ 6, 10, 18, 255 });
            DrawText("THE M.Kz STUDIO", sw/2 - 220, sh/2 - 70, 52, GOLD);
            DrawText("SF VICE CITY  3D  |  V3 TEXTURED C++", sw/2 - 220, sh/2 - 8, 22, RAYWHITE);
            DrawRectangle(sw/2 - 240, sh/2 + 44, 480, 16, { 30, 41, 59, 255 });
            DrawRectangle(sw/2 - 240, sh/2 + 44, (int)(480 * pct), 16, GOLD);
            DrawText(TextFormat("Loading %d%%", (int)(pct * 100)), sw/2 - 58, sh/2 + 72, 20, LIGHTGRAY);
            EndDrawing();
            continue;
        }

        // Slow real-life 24h cycle
        dayHours = fmodf(dayHours + (dt * 24.0f / DAY_SECONDS), 24.0f);
        Color skyDay = { 108, 178, 248, 255 }, skySet = { 226, 120, 74, 255 }, skyNgt = { 12, 18, 36, 255 };
        Color sky = skyDay; float nightAmt = 0.0f;
        if (dayHours >= 5.0f && dayHours < 7.5f) { float k = (dayHours - 5.0f) / 2.5f; sky = LerpCol(skyNgt, skySet, k); nightAmt = 1.0f - k; }
        else if (dayHours >= 7.5f && dayHours < 16.5f) { sky = skyDay; nightAmt = 0.0f; }
        else if (dayHours >= 16.5f && dayHours < 19.2f) { float k = (dayHours - 16.5f) / 2.7f; sky = LerpCol(skyDay, skySet, k); nightAmt = k * 0.6f; }
        else if (dayHours >= 19.2f && dayHours < 21.0f) { float k = (dayHours - 19.2f) / 1.8f; sky = LerpCol(skySet, skyNgt, k); nightAmt = 0.6f + k * 0.4f; }
        else { sky = skyNgt; nightAmt = 1.0f; }
        bool nightOn = (nightAmt > 0.35f);

        if (doorCooldown > 0) doorCooldown -= dt;
        if (camCooldown > 0)  camCooldown -= dt;
        if (phoneCooldown > 0) phoneCooldown -= dt;
        if (toastTimer > 0) toastTimer -= dt;

        Rectangle btnLeft  = { 24, (float)sh - 96, 86, 74 };
        Rectangle btnRight = { 122, (float)sh - 96, 86, 74 };
        Rectangle btnBrake = { (float)sw - 210, (float)sh - 96, 86, 74 };
        Rectangle btnGas   = { (float)sw - 110, (float)sh - 96, 86, 74 };
        Rectangle btnBoost = { (float)sw - 294, (float)sh - 88, 72, 60 };
        Rectangle btnDoor  = { (float)sw - 96, (float)sh - 270, 72, 66 };
        Rectangle btnCam   = { (float)sw - 96, (float)sh - 192, 72, 50 };
        Rectangle btnPhone = { (float)sw - 96, (float)sh - 134, 72, 30 };

        bool left = IsKeyDown(KEY_A), right = IsKeyDown(KEY_D);
        bool up = IsKeyDown(KEY_W), down = IsKeyDown(KEY_S), boost = IsKeyDown(KEY_LEFT_SHIFT);
        for (int i = 0; i < GetTouchPointCount(); i++) {
            Vector2 tp = GetTouchPosition(i);
            if (CheckCollisionPointRec(tp, btnLeft))  left = true;
            if (CheckCollisionPointRec(tp, btnRight)) right = true;
            if (CheckCollisionPointRec(tp, btnBrake)) down = true;
            if (CheckCollisionPointRec(tp, btnGas))   up = true;
            if (CheckCollisionPointRec(tp, btnBoost)) boost = true;
        }

        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            Vector2 mp = GetMousePosition();
            if (phoneOpen && !inCar) {
                if (CheckCollisionPointRec(mp, { (float)sw/2 + 122, (float)sh/2 - 208, 42, 42 })) phoneOpen = false;
                int codes[6] = { 1002, 1015, 1050, 1088, 1405, 1650 };
                Color cols[6] = { GOLD, RED, LIGHTGRAY, { 22, 42, 92, 255 }, SKYBLUE, DARKGREEN };
                int stls[6] = { 0, 0, 1, 2, 0, 1 };
                const char* nms[6] = { "Bugatti GT", "Viper Red", "Land Cruiser", "Police AWD", "F1 Cyan", "Tank Olive" };
                for (int k = 0; k < 6; k++) {
                    Rectangle br = { (float)sw/2 - 140 + (k % 2) * 146, (float)sh/2 - 110 + (k / 2) * 56, 134, 46 };
                    if (CheckCollisionPointRec(mp, br)) {
                        carCode = codes[k]; carColor = cols[k]; carStyle = stls[k]; carName = nms[k];
                        carPos = { Clamp(playerPos.x - 4.0f, -10.5f, 10.5f), 0, playerPos.z };
                        carSpeed = 0; phoneOpen = false; toastMsg = nms[k]; toastTimer = 2.0f;
                    }
                }
                Color paints[5] = { GOLD, RED, BLUE, LIME, WHITE };
                for (int k = 0; k < 5; k++) {
                    if (CheckCollisionPointRec(mp, { (float)sw/2 - 138 + k * 56, (float)sh/2 + 86, 46, 38 })) {
                        carColor = paints[k]; toastMsg = "Repainted!"; toastTimer = 1.6f;
                    }
                }
                if (CheckCollisionPointRec(mp, { (float)sw/2 - 138, (float)sh/2 + 144, 276, 44 })) {
                    playerPos = { 13.8f, 0.24f, 18.0f }; carPos = { 6.5f, 0, 14.0f };
                    carSpeed = 0; phoneOpen = false; toastMsg = "Reset Position"; toastTimer = 1.8f;
                }
            } else if (CheckCollisionPointRec(mp, btnDoor) && doorCooldown <= 0) {
                doorCooldown = 0.35f;
                if (!inCar && Vector3Distance(playerPos, carPos) < 9.0f) { inCar = true; phoneOpen = false; toastMsg = carName; toastTimer = 1.8f; }
                else if (inCar) { inCar = false; playerPos = { Clamp(carPos.x + 2.8f, -15.5f, 22.0f), 0.24f, carPos.z }; playerYaw = carYaw; }
                else { toastMsg = "Move closer to your car"; toastTimer = 1.5f; }
            } else if (CheckCollisionPointRec(mp, btnCam) && camCooldown <= 0) {
                camCooldown = 0.25f; camMode = (camMode + 1) % 5; toastMsg = CAM_NAMES[camMode]; toastTimer = 1.2f;
            } else if (CheckCollisionPointRec(mp, btnPhone) && phoneCooldown <= 0) {
                phoneCooldown = 0.25f;
                if (!inCar) phoneOpen = !phoneOpen;
                else { toastMsg = "Exit car to use phone"; toastTimer = 1.6f; }
            }
        }

        // Physics
        bool pMoving = false;
        if (!inCar) {
            if (left) playerYaw += 2.6f * dt;
            if (right) playerYaw -= 2.6f * dt;
            float spd = (up ? 1.0f : (down ? -1.0f : 0.0f)) * (boost ? 9.6f : 4.6f);
            pMoving = fabsf(spd) > 0.2f;
            playerPos.x = Clamp(playerPos.x + sinf(playerYaw) * spd * dt, -15.8f, 38.0f);
            playerPos.z = Clamp(playerPos.z + cosf(playerYaw) * spd * dt, -WORLD_HALF, WORLD_HALF);
            walkPhase += dt * (pMoving ? (boost ? 11.5f : 7.0f) : 2.2f);
        } else {
            float bMul = (boost && up) ? 1.48f : 1.0f;
            if (up) carSpeed += 20.0f * bMul * dt;
            else if (down) carSpeed -= (carSpeed > 1.0f ? 32.0f : 14.0f) * dt;
            else carSpeed *= powf(0.30f, dt);
            carSpeed = Clamp(carSpeed, -15.0f, 62.0f * bMul);
            float tSteer = (left ? 0.52f : 0.0f) - (right ? 0.52f : 0.0f);
            carSteer += (tSteer - carSteer) * fminf(1.0f, dt * 8.5f);
            float df = (carSpeed >= 0 ? 1.0f : -1.0f) * fminf(1.0f, fabsf(carSpeed) / 7.5f);
            carYaw += carSteer * df * 3.1f * (1.0f / (1.0f + fabsf(carSpeed) * 0.016f)) * dt;
            carPos.x = Clamp(carPos.x + sinf(carYaw) * carSpeed * dt, -11.0f, 11.0f);
            carPos.z = Clamp(carPos.z + cosf(carYaw) * carSpeed * dt, -WORLD_HALF, WORLD_HALF);
            wheelSpin += (carSpeed * dt / 0.36f) * RAD2DEG;
            carRoll  += (-carSteer * fminf(1.0f, fabsf(carSpeed) / 22.0f) * 7.5f - carRoll) * fminf(1.0f, dt * 8.0f);
            carPitch += ((up ? -2.4f * bMul : (down && carSpeed > 2.0f ? 3.5f : 0.0f)) - carPitch) * fminf(1.0f, dt * 8.0f);
            if ((fabsf(carSteer) > 0.25f && fabsf(carSpeed) > 16.0f) || (down && carSpeed > 10.0f) || (boost && up)) {
                puffTimer += dt;
                if (puffTimer > 0.06f) { puffTimer = 0; SpawnPuff({ carPos.x - sinf(carYaw) * 2.0f, 0.25f, carPos.z - cosf(carYaw) * 2.0f }, (boost && up) ? SKYBLUE : LIGHTGRAY, 0.35f); }
            }
        }

        float focusZ = inCar ? carPos.z : playerPos.z;
        for (int i = 0; i < 5; i++) {
            traffic[i].z += traffic[i].dir * traffic[i].speed * dt;
            if (traffic[i].z > focusZ + 170.0f) traffic[i].z = focusZ - 170.0f;
            if (traffic[i].z < focusZ - 170.0f) traffic[i].z = focusZ + 170.0f;
            if (inCar && fabsf(carPos.x - traffic[i].x) < 2.2f && fabsf(carPos.z - traffic[i].z) < 4.2f) {
                carSpeed *= -0.35f; traffic[i].z += (traffic[i].z >= carPos.z ? 6.0f : -6.0f); toastMsg = "CRASH!"; toastTimer = 0.9f;
            }
        }
        for (int i = 0; i < 6; i++) {
            peds[i].z += peds[i].dir * peds[i].speed * dt; peds[i].phase += dt * 6.5f;
            if (peds[i].z > focusZ + 140.0f) peds[i].z = focusZ - 140.0f;
            if (peds[i].z < focusZ - 140.0f) peds[i].z = focusZ + 140.0f;
        }
        for (int i = 0; i < MAX_PUFFS; i++) { if (puffs[i].life > 0) { puffs[i].life -= dt; puffs[i].pos.y += dt * 0.9f; puffs[i].size += dt * 0.6f; } }

        // Anti-clipping Camera
        Vector3 focus = inCar ? carPos : playerPos;
        float hdg = inCar ? carYaw : playerYaw;
        Vector3 fwd = { sinf(hdg), 0, cosf(hdg) }, rv = { cosf(hdg), 0, -sinf(hdg) };
        if (camMode == CAM_CHASE) { cam.position = Vector3Add(focus, { -fwd.x * (inCar ? 8.2f : 5.2f), inCar ? 3.2f : 2.6f, -fwd.z * (inCar ? 8.2f : 5.2f) }); cam.target = Vector3Add(focus, { 0, inCar ? 1.15f : 1.45f, 0 }); }
        else if (camMode == CAM_CLOSE) { cam.position = Vector3Add(focus, { -fwd.x * (inCar ? 5.5f : 3.5f), 2.0f, -fwd.z * (inCar ? 5.5f : 3.5f) }); cam.target = Vector3Add(focus, { 0, inCar ? 1.0f : 1.4f, 0 }); }
        else if (camMode == CAM_HOOD) { cam.position = Vector3Add(focus, { fwd.x * 0.8f, inCar ? 1.45f : 1.75f, fwd.z * 0.8f }); cam.target = Vector3Add(cam.position, Vector3Scale(fwd, 18.0f)); }
        else if (camMode == CAM_SIDE) { cam.position = Vector3Add(focus, { rv.x * 6.5f, 2.2f, rv.z * 6.5f }); cam.target = Vector3Add(focus, { 0, 1.1f, 0 }); }
        else { cam.position = Vector3Add(focus, { 0, 26.0f, 8.0f }); cam.target = focus; }
        cam.position.x = Clamp(cam.position.x, -16.8f, 38.0f);
        float kmh = fabsf(carSpeed) * 3.6f;
        cam.fovy = inCar ? 58.0f + fminf(15.0f, kmh * 0.08f) : 58.0f;

        // Render Textured 100 km World
        BeginDrawing();
        ClearBackground(sky);
        BeginMode3D(cam);

            int startSeg = (int)floorf((focusZ - 180.0f) / 36.0f);
            int endSeg   = (int)floorf((focusZ + 180.0f) / 36.0f);
            bool beaconOn = sinf(tNow * 3.5f) > 0.2f;
            bool flashPol = ((int)(tNow * 9.0f) % 2) == 0;
            Color tint = nightOn ? (Color){ 170, 185, 220, 255 } : WHITE;

            for (int seg = startSeg; seg <= endSeg; seg++) {
                float wz = seg * 36.0f;
                // Textured road, beach & ocean tiles
                DrawModel(roadMod,  { 0.0f, 0.0f, wz }, 1.0f, tint);
                DrawModel(sandMod,  { 31.0f, -0.04f, wz }, 1.0f, tint);
                DrawModel(oceanMod, { 175.0f, -0.22f, wz + sinf(tNow * 0.6f) * 1.4f }, 1.0f, tint);
                DrawPlane({ 45.5f, -0.14f, wz }, { 2.8f, 36.2f }, Fade(RAYWHITE, 0.55f));
                DrawCube({ -14.8f, 0.12f, wz }, 5.6f, 0.24f, 36.1f, { 116, 122, 132, 255 });
                DrawCube({  14.8f, 0.12f, wz }, 5.6f, 0.24f, 36.1f, { 116, 122, 132, 255 });

                // Textured Skyscraper with rooftop AC & blinking beacon
                float h = 30.0f + fabsf(HashF(seg * 13)) * 50.0f;
                float bw = 15.5f + fabsf(HashF(seg * 7)) * 4.5f;
                Model& bm = (seg % 2 == 0) ? bldgMod1 : bldgMod2;
                DrawModelEx(bm, { -29.0f, h * 0.5f, wz }, { 0, 1, 0 }, 0, { bw, h, 24.0f }, tint);
                DrawCube({ -29.0f, h + 1.2f, wz }, 5.2f, 2.4f, 5.2f, DARKGRAY);
                if (h > 52.0f) DrawSphere({ -29.0f, h + 5.2f, wz }, 0.50f, beaconOn ? RED : MAROON);

                // Realistic Palm Tree + Streetlamp
                DrawPalmTree({ 16.4f, 0.12f, wz + 8.0f }, sinf(tNow * 1.3f + seg) * 0.22f);
                DrawCylinder({ 12.6f, 0, wz }, 0.10f, 0.08f, 7.4f, 6, DARKGRAY);
                DrawCube({ 11.4f, 7.4f, wz }, 2.4f, 0.14f, 0.16f, DARKGRAY);
                DrawCube({ 10.6f, 7.3f, wz }, 0.72f, 0.12f, 0.36f, nightOn ? GOLD : LIGHTGRAY);
            }

            // Moving Traffic
            for (int i = 0; i < 5; i++) {
                DrawVehicle3D({ traffic[i].x, 0, traffic[i].z }, traffic[i].dir == 1 ? 0 : PI,
                              0, 0, 0, wheelSpin * 0.5f, traffic[i].color, traffic[i].style, false, nightOn, flashPol);
            }
            // Walking Pedestrians + Zain & Maya
            for (int i = 0; i < 6; i++) {
                DrawPerson({ peds[i].x, 0.12f, peds[i].z }, peds[i].dir == 1 ? 0 : PI,
                           peds[i].phase, true, false, peds[i].shirt, peds[i].pants, BEIGE, DARKBROWN);
            }
            DrawPerson({ 15.2f, 0.12f, 10.5f }, -0.45f, tNow * 2.0f, false, false, TEAL, DARKGRAY, BEIGE, BLACK);
            DrawPerson({ 12.4f, 0.12f, 9.6f }, 0.35f, tNow * 2.2f, false, false, DARKGREEN, BLACK, BEIGE, DARKBROWN);

            // Player Car & Solaria
            DrawVehicle3D(carPos, carYaw, carRoll, carPitch, carSteer * RAD2DEG, wheelSpin,
                          carColor, carStyle, down && inCar, nightOn, flashPol);
            if (!inCar) {
                DrawPerson(playerPos, playerYaw, walkPhase, pMoving, boost,
                           { 196, 30, 30, 255 }, { 28, 38, 56, 255 }, BEIGE, BLACK);
            }
            for (int i = 0; i < MAX_PUFFS; i++) {
                if (puffs[i].life > 0) DrawSphere(puffs[i].pos, puffs[i].size, Fade(puffs[i].col, puffs[i].life));
            }
        EndMode3D();

        // HUD
        int hh = (int)dayHours, mm = (int)((dayHours - hh) * 60.0f);
        DrawRectangleRounded({ 14, 12, 340, 42 }, 0.45f, 8, Fade({ 10, 14, 24, 255 }, 0.78f));
        DrawText(TextFormat("THE M.Kz  |  %02d:%02d  |  %s  |  %d KM/H", hh, mm, CAM_NAMES[camMode], (int)kmh), 26, 24, 18, GOLD);
        if (toastTimer > 0) {
            DrawRectangleRounded({ (float)sw/2 - 120, 62, 240, 34 }, 0.5f, 8, Fade({ 15, 23, 42, 255 }, 0.88f));
            DrawText(toastMsg, sw/2 - MeasureText(toastMsg, 18)/2, 70, 18, RAYWHITE);
        }

        DrawCarDoorButton(btnDoor, inCar);
        DrawRectangleRounded(btnCam, 0.30f, 8, Fade({ 37, 99, 235, 255 }, 0.88f)); DrawText("CAM", (int)btnCam.x + 18, (int)btnCam.y + 16, 18, WHITE);
        DrawRectangleRounded(btnPhone, 0.35f, 8, Fade(inCar ? DARKGRAY : (Color){ 15, 23, 42, 255 }, 0.88f));
        DrawText(inCar ? "LOCK" : "PHONE", (int)btnPhone.x + (inCar ? 15 : 8), (int)btnPhone.y + 7, 16, inCar ? LIGHTGRAY : GOLD);

        DrawRectangleRounded(btnLeft, 0.25f, 8, Fade(BLACK, 0.65f));  DrawText("<", (int)btnLeft.x + 34, (int)btnLeft.y + 20, 34, WHITE);
        DrawRectangleRounded(btnRight, 0.25f, 8, Fade(BLACK, 0.65f)); DrawText(">", (int)btnRight.x + 34, (int)btnRight.y + 20, 34, WHITE);
        DrawRectangleRounded(btnBoost, 0.25f, 8, Fade(ORANGE, 0.78f)); DrawText(inCar ? "N2O" : "RUN", (int)btnBoost.x + 16, (int)btnBoost.y + 20, 20, BLACK);
        DrawRectangleRounded(btnBrake, 0.25f, 8, Fade(MAROON, 0.78f)); DrawText("B", (int)btnBrake.x + 34, (int)btnBrake.y + 20, 32, WHITE);
        DrawRectangleRounded(btnGas, 0.25f, 8, Fade(GREEN, 0.78f));    DrawText("G", (int)btnGas.x + 34, (int)btnGas.y + 20, 32, WHITE);

        if (phoneOpen && !inCar) {
            Rectangle pBox = { (float)sw/2 - 160, (float)sh/2 - 215, 320, 420 };
            DrawRectangleRounded(pBox, 0.08f, 10, Fade({ 12, 18, 34, 255 }, 0.96f));
            DrawRectangleRoundedLinesEx(pBox, 0.08f, 10, 2.5f, GOLD);
            DrawText("SOLARIA PHONE", sw/2 - 140, sh/2 - 196, 20, GOLD);
            DrawRectangleRounded({ (float)sw/2 + 122, (float)sh/2 - 208, 42, 42 }, 0.4f, 6, RED);
            DrawText("X", sw/2 + 136, sh/2 - 198, 22, WHITE);
            DrawText(TextFormat("Car: %s (%d)", carName, carCode), sw/2 - 140, sh/2 - 148, 17, LIGHTGRAY);
            const char* labels[6] = { "1002 Bugatti", "1015 Viper", "1050 SUV", "1088 Police", "1405 F1", "1650 Tank" };
            for (int k = 0; k < 6; k++) {
                Rectangle br = { (float)sw/2 - 140 + (k % 2) * 146, (float)sh/2 - 110 + (k / 2) * 56, 134, 46 };
                DrawRectangleRounded(br, 0.25f, 6, { 30, 41, 59, 255 });
                DrawText(labels[k], (int)br.x + 12, (int)br.y + 15, 16, WHITE);
            }
            Color paints[5] = { GOLD, RED, BLUE, LIME, WHITE };
            for (int k = 0; k < 5; k++) DrawRectangleRounded({ (float)sw/2 - 138 + k * 56, (float)sh/2 + 86, 46, 38 }, 0.25f, 6, paints[k]);
            DrawRectangleRounded({ (float)sw/2 - 138, (float)sh/2 + 144, 276, 44 }, 0.25f, 6, DARKGREEN);
            DrawText("RESET POSITION", sw/2 - 80, sh/2 + 157, 18, WHITE);
        }
        EndDrawing();
    }
    UnloadModel(roadMod); UnloadModel(sandMod); UnloadModel(oceanMod); UnloadModel(bldgMod1); UnloadModel(bldgMod2);
    UnloadTexture(texRoad); UnloadTexture(texSand); UnloadTexture(texOcean); UnloadTexture(texBldg1); UnloadTexture(texBldg2);
    CloseWindow();
    return 0;
}
