// ============================================================================
//  THE M.Kz STUDIO  |  SAN FRANCISCO VICE CITY 3D (Pure C++17 / Raylib 5.5)
//  Version: v5 — Approved Icon HUD (Walk / Drive / Fly) + Minimal Hex Splash
// ============================================================================
#include <raylib.h>
#include <rlgl.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>

static inline Color C(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255) {
    return Color{ r, g, b, a };
}
static inline float ClampF(float v, float lo, float hi) { return (v < lo) ? lo : (v > hi ? hi : v); }
static inline float LerpF(float a, float b, float t) { return a + (b - a) * t; }
static inline Color LerpC(Color a, Color b, float t) {
    t = ClampF(t, 0.0f, 1.0f);
    return C(
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t)
    );
}
static inline float Dist2D(float x1, float z1, float x2, float z2) {
    float dx = x2 - x1, dz = z2 - z1;
    return std::sqrt(dx * dx + dz * dz);
}
static inline float WrapAngle(float a) {
    while (a >  3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}
static inline float Deg(float rad) { return rad * 57.2957795f; }

static constexpr float WORLD_HALF       = 50000.0f;
static constexpr float ROAD_CENTER_X    = 0.0f;
static constexpr float ROAD_WIDTH       = 18.0f;
static constexpr float WALK_SIDE_X      = 12.5f;
static constexpr float BEACH_START_X    = 16.5f;
static constexpr float OCEAN_START_X    = 58.0f;
static constexpr float HELIPAD_X        = 28.0f;
static constexpr float HELIPAD_Z        = 22.0f;
static constexpr float BRIDGE_Z         = -185.0f;
static constexpr float DAY_DURATION_SEC = 1800.0f;
static constexpr float SPLASH_DURATION  = 5.0f;

enum GameMode   { MODE_WALK = 0, MODE_DRIVE = 1, MODE_FLY = 2 };
enum GameCamMode { CAM_CHASE = 0, CAM_CLOSE = 1, CAM_HOOD = 2, CAM_SIDE = 3, CAM_DRONE = 4, CAM_COUNT = 5 };
enum WeaponType { WEP_FIST = 0, WEP_9MM = 1, WEP_AK47 = 2, WEP_COUNT = 3 };

struct TouchInput {
    std::vector<Vector2> points;
    void Update() {
        points.clear();
        int tc = GetTouchPointCount();
        if (tc > 0) {
            for (int i = 0; i < tc; i++) points.push_back(GetTouchPosition(i));
        } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            points.push_back(GetMousePosition());
        }
    }
    bool DownInCircle(Vector2 center, float r, Vector2* outPos = nullptr) const {
        for (const auto& p : points) {
            if (CheckCollisionPointCircle(p, center, r)) {
                if (outPos) *outPos = p;
                return true;
            }
        }
        return false;
    }
    bool DownInRect(Rectangle rec) const {
        for (const auto& p : points) {
            if (CheckCollisionPointRec(p, rec)) return true;
        }
        return false;
    }
};

struct EdgeButton {
    bool prev = false;
    bool JustPressed(bool now) { bool f = now && !prev; prev = now; return f; }
};

struct Particle { Vector3 pos, vel; float life, maxLife, size; Color col; };
struct Tracer { Vector3 a, b; float life; Color col; };
struct TrafficCar { float x, z, yaw, speed, targetSpeed; int lane; bool isPolice; Color body; float hitFlash; };
struct NPC { float x, z, dir, speed, phase; Color shirt, pants; float hp; bool alive; float hitFlash; };
struct BuildingDef { float x, z, w, h, d; int texType; Color tint; bool pyramid; };
struct PalmDef { float x, z, height, lean, rot; };

static Texture2D MakeAsphaltTexture() {
    const int W = 256, H = 256;
    Image img = GenImageColor(W, H, C(46, 48, 52));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned char v = (unsigned char)(42 + (((x * 37 + y * 17) ^ (x * y)) & 15));
            ImageDrawPixel(&img, x, y, C(v, v + 1, v + 4));
        }
    ImageDrawRectangle(&img, 6, 0, 5, H, C(230, 232, 235));
    ImageDrawRectangle(&img, W - 11, 0, 5, H, C(230, 232, 235));
    ImageDrawRectangle(&img, W / 2 - 5, 0, 3, H, C(235, 190, 55));
    ImageDrawRectangle(&img, W / 2 + 2, 0, 3, H, C(235, 190, 55));
    for (int y = 16; y < H; y += 64) {
        ImageDrawRectangle(&img, W / 4 - 2, y, 4, 34, C(225, 225, 225));
        ImageDrawRectangle(&img, (W * 3) / 4 - 2, y, 4, 34, C(225, 225, 225));
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

static Texture2D MakeSandTexture() {
    const int W = 128, H = 128;
    Image img = GenImageColor(W, H, C(224, 196, 146));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int n = ((x * 73 + y * 19) ^ (x + y * 3)) & 15;
            ImageDrawPixel(&img, x, y, C((unsigned char)(214 + n), (unsigned char)(185 + n), (unsigned char)(132 + n)));
        }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

static Texture2D MakeOceanTexture() {
    const int W = 128, H = 128;
    Image img = GenImageColor(W, H, C(22, 118, 168));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float wave = std::sin(x * 0.14f + y * 0.08f) * 14.0f + std::cos(y * 0.22f) * 8.0f;
            ImageDrawPixel(&img, x, y, C((unsigned char)ClampF(20 + wave * 0.5f, 10, 60),
                                         (unsigned char)ClampF(112 + wave, 80, 175),
                                         (unsigned char)ClampF(165 + wave, 120, 220)));
        }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

static Texture2D MakeBuildingTexture(bool warm, bool nightLit) {
    const int W = 128, H = 256;
    Image img = GenImageColor(W, H, warm ? C(196, 184, 168) : C(148, 164, 182));
    for (int row = 0; row < 16; row++)
        for (int col = 0; col < 8; col++) {
            int wx = 6 + col * 15, wy = 8 + row * 15;
            int seed = (row * 13 + col * 29 + (warm ? 7 : 3)) % 11;
            Color wc = (nightLit && seed > 4)
                ? ((seed % 2 == 0) ? C(255, 224, 148) : C(170, 228, 255))
                : (warm ? C(70, 92, 118) : C(52, 74, 102));
            ImageDrawRectangle(&img, wx, wy, 10, 10, wc);
            ImageDrawRectangle(&img, wx, wy, 10, 2, C(200, 225, 250, 90));
        }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

static void DrawPillBox(Rectangle r, float roundness, Color fill, Color border, float borderW = 2.0f) {
    if (borderW > 0.0f) {
        Rectangle outer{ r.x - borderW, r.y - borderW, r.width + borderW * 2.0f, r.height + borderW * 2.0f };
        DrawRectangleRounded(outer, roundness, 10, border);
    }
    DrawRectangleRounded(r, roundness, 10, fill);
}

static void DrawRingButton(Vector2 c, float r, Color fill, Color border, float thickness = 2.5f) {
    DrawCircleV(c, r, fill);
    DrawRing(c, r - thickness, r, 0.0f, 360.0f, 36, border);
}

static void DrawCarDoorIcon(Vector2 c, float s, Color col) {
    float w = s * 0.85f, h = s * 0.72f, x = c.x - w * 0.5f, y = c.y - h * 0.45f;
    DrawRectangleRounded(Rectangle{ x, y + h * 0.36f, w, h * 0.64f }, 0.18f, 6, col);
    Vector2 tl{ x + w * 0.28f, y }, tr{ x + w * 0.96f, y }, br{ x + w * 0.96f, y + h * 0.40f }, bl{ x + w * 0.04f, y + h * 0.40f };
    DrawLineEx(tl, tr, 3.0f, col);
    DrawLineEx(tr, br, 3.0f, col);
    DrawLineEx(bl, tl, 3.0f, col);
    DrawRectangleRounded(Rectangle{ x + w * 0.62f, y + h * 0.54f, w * 0.24f, h * 0.10f }, 0.5f, 4, C(20, 26, 36, 230));
}

static void DrawRunIcon(Vector2 c, float s, Color col) {
    DrawCircleV(Vector2{ c.x + s * 0.14f, c.y - s * 0.34f }, s * 0.12f, col);
    DrawLineEx(Vector2{ c.x + s * 0.08f, c.y - s * 0.20f }, Vector2{ c.x - s * 0.06f, c.y + s * 0.08f }, 4.0f, col);
    DrawLineEx(Vector2{ c.x + s * 0.06f, c.y - s * 0.14f }, Vector2{ c.x + s * 0.30f, c.y - s * 0.04f }, 3.2f, col);
    DrawLineEx(Vector2{ c.x + s * 0.04f, c.y - s * 0.14f }, Vector2{ c.x - s * 0.22f, c.y - s * 0.06f }, 3.2f, col);
    DrawLineEx(Vector2{ c.x - s * 0.06f, c.y + s * 0.08f }, Vector2{ c.x + s * 0.24f, c.y + s * 0.28f }, 3.6f, col);
    DrawLineEx(Vector2{ c.x + s * 0.24f, c.y + s * 0.28f }, Vector2{ c.x + s * 0.12f, c.y + s * 0.44f }, 3.2f, col);
    DrawLineEx(Vector2{ c.x - s * 0.06f, c.y + s * 0.08f }, Vector2{ c.x - s * 0.28f, c.y + s * 0.22f }, 3.6f, col);
    DrawLineEx(Vector2{ c.x - s * 0.28f, c.y + s * 0.22f }, Vector2{ c.x - s * 0.38f, c.y + s * 0.40f }, 3.2f, col);
}

static void DrawAimIcon(Vector2 c, float r, Color col, bool active) {
    float thick = active ? 3.2f : 2.4f;
    DrawRing(c, r * 0.56f, r * 0.56f + thick, 0.0f, 360.0f, 32, col);
    DrawLineEx(Vector2{ c.x - r * 0.92f, c.y }, Vector2{ c.x - r * 0.30f, c.y }, thick, col);
    DrawLineEx(Vector2{ c.x + r * 0.30f, c.y }, Vector2{ c.x + r * 0.92f, c.y }, thick, col);
    DrawLineEx(Vector2{ c.x, c.y - r * 0.92f }, Vector2{ c.x, c.y - r * 0.30f }, thick, col);
    DrawLineEx(Vector2{ c.x, c.y + r * 0.30f }, Vector2{ c.x, c.y + r * 0.92f }, thick, col);
    DrawCircleV(c, active ? r * 0.16f : r * 0.11f, active ? C(255, 86, 86) : col);
}

static void DrawGunIcon(Vector2 c, float s, WeaponType w, Color col) {
    if (w == WEP_FIST) {
        DrawRectangleRounded(Rectangle{ c.x - s * 0.28f, c.y - s * 0.18f, s * 0.56f, s * 0.38f }, 0.35f, 6, col);
        DrawLineEx(Vector2{ c.x - s * 0.14f, c.y - s * 0.18f }, Vector2{ c.x - s * 0.14f, c.y + s * 0.06f }, 2.2f, C(18, 22, 30, 220));
        DrawLineEx(Vector2{ c.x, c.y - s * 0.18f }, Vector2{ c.x, c.y + s * 0.06f }, 2.2f, C(18, 22, 30, 220));
        DrawLineEx(Vector2{ c.x + s * 0.14f, c.y - s * 0.18f }, Vector2{ c.x + s * 0.14f, c.y + s * 0.06f }, 2.2f, C(18, 22, 30, 220));
    } else if (w == WEP_9MM) {
        DrawRectangleRounded(Rectangle{ c.x - s * 0.42f, c.y - s * 0.22f, s * 0.86f, s * 0.22f }, 0.2f, 4, col);
        DrawRectangleRounded(Rectangle{ c.x - s * 0.36f, c.y - s * 0.02f, s * 0.26f, s * 0.40f }, 0.2f, 4, col);
        DrawRectangle((int)(c.x + s * 0.30f), (int)(c.y - s * 0.28f), (int)(s * 0.10f), (int)(s * 0.08f), col);
    } else {
        DrawRectangle((int)(c.x - s * 0.56f), (int)(c.y - s * 0.10f), (int)(s * 0.30f), (int)(s * 0.20f), col);
        DrawRectangle((int)(c.x - s * 0.26f), (int)(c.y - s * 0.16f), (int)(s * 0.50f), (int)(s * 0.20f), col);
        DrawRectangle((int)(c.x + s * 0.24f), (int)(c.y - s * 0.12f), (int)(s * 0.38f), (int)(s * 0.09f), col);
        DrawRectangle((int)(c.x - s * 0.16f), (int)(c.y + s * 0.04f), (int)(s * 0.14f), (int)(s * 0.26f), col);
        DrawLineEx(Vector2{ c.x + s * 0.06f, c.y + s * 0.04f }, Vector2{ c.x + s * 0.16f, c.y + s * 0.34f }, 7.0f, col);
    }
}

static void DrawSwapBadge(Vector2 c, float r, Color col) {
    DrawCircleV(c, r, C(24, 30, 42, 230));
    DrawRing(c, r - 2.0f, r, 0, 360, 20, col);
    DrawLineEx(Vector2{ c.x - r * 0.45f, c.y - r * 0.16f }, Vector2{ c.x + r * 0.40f, c.y - r * 0.16f }, 2.0f, col);
    DrawLineEx(Vector2{ c.x + r * 0.18f, c.y - r * 0.40f }, Vector2{ c.x + r * 0.44f, c.y - r * 0.16f }, 2.0f, col);
    DrawLineEx(Vector2{ c.x + r * 0.45f, c.y + r * 0.16f }, Vector2{ c.x - r * 0.40f, c.y + r * 0.16f }, 2.0f, col);
    DrawLineEx(Vector2{ c.x - r * 0.18f, c.y + r * 0.40f }, Vector2{ c.x - r * 0.44f, c.y + r * 0.16f }, 2.0f, col);
}

static void DrawHeartIcon(Vector2 c, float s, Color col) {
    DrawCircleV(Vector2{ c.x - s * 0.26f, c.y - s * 0.15f }, s * 0.28f, col);
    DrawCircleV(Vector2{ c.x + s * 0.26f, c.y - s * 0.15f }, s * 0.28f, col);
    DrawTriangle(Vector2{ c.x - s * 0.52f, c.y - s * 0.04f }, Vector2{ c.x, c.y + s * 0.54f }, Vector2{ c.x + s * 0.52f, c.y - s * 0.04f }, col);
}

static void DrawPlusIcon(Vector2 c, float s, Color col) {
    DrawRectangleRounded(Rectangle{ c.x - s * 0.16f, c.y - s * 0.46f, s * 0.32f, s * 0.92f }, 0.3f, 4, col);
    DrawRectangleRounded(Rectangle{ c.x - s * 0.46f, c.y - s * 0.16f, s * 0.92f, s * 0.32f }, 0.3f, 4, col);
}

static void DrawSportsCar3D(Vector3 pos, float yaw, float steer, float roll, float pitch, Color body, bool nightMode, bool braking, bool isPolice, float time) {
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(Deg(yaw), 0.0f, 1.0f, 0.0f);
    rlRotatef(Deg(pitch), 1.0f, 0.0f, 0.0f);
    rlRotatef(Deg(roll), 0.0f, 0.0f, 1.0f);

    DrawCube(Vector3{ 0.0f, 0.04f, 0.0f }, 2.35f, 0.02f, 4.75f, C(10, 12, 16, 120));
    DrawCube(Vector3{ 0.0f, 0.58f, 0.0f }, 2.08f, 0.62f, 4.45f, body);
    DrawCube(Vector3{ 0.0f, 0.78f, 1.35f }, 1.94f, 0.28f, 1.50f, body);
    DrawCube(Vector3{ 0.0f, 1.12f, -0.18f }, 1.66f, 0.52f, 2.15f, C(24, 34, 48));
    DrawCube(Vector3{ 0.0f, 1.36f, -0.18f }, 1.58f, 0.10f, 1.78f, body);
    DrawCube(Vector3{ 0.0f, 0.36f, -2.22f }, 1.90f, 0.24f, 0.12f, C(25, 28, 34));
    DrawCylinderEx(Vector3{ -0.58f, 0.36f, -2.18f }, Vector3{ -0.58f, 0.36f, -2.32f }, 0.10f, 0.10f, 10, C(170, 175, 182));
    DrawCylinderEx(Vector3{  0.58f, 0.36f, -2.18f }, Vector3{  0.58f, 0.36f, -2.32f }, 0.10f, 0.10f, 10, C(170, 175, 182));
    DrawCube(Vector3{ 0.0f, 1.06f, -2.02f }, 1.92f, 0.08f, 0.34f, C(30, 32, 38));

    DrawCube(Vector3{ 0.0f, 0.72f, -2.23f }, 1.76f, 0.10f, 0.06f, braking ? C(255, 35, 35) : C(180, 28, 32));
    DrawCube(Vector3{ -0.72f, 0.64f, 2.24f }, 0.42f, 0.14f, 0.06f, C(255, 248, 210));
    DrawCube(Vector3{  0.72f, 0.64f, 2.24f }, 0.42f, 0.14f, 0.06f, C(255, 248, 210));

    if (isPolice) {
        bool flash = ((int)(time * 8.0f) % 2) == 0;
        DrawCube(Vector3{ -0.35f, 1.48f, -0.10f }, 0.56f, 0.14f, 0.24f, flash ? C(255, 40, 40) : C(120, 20, 20));
        DrawCube(Vector3{  0.35f, 1.48f, -0.10f }, 0.56f, 0.14f, 0.24f, flash ? C(20, 40, 120) : C(45, 135, 255));
    }
    if (nightMode) {
        DrawCube(Vector3{ -0.72f, 0.22f, 8.2f }, 1.8f, 0.04f, 12.0f, C(255, 246, 195, 36));
        DrawCube(Vector3{  0.72f, 0.22f, 8.2f }, 1.8f, 0.04f, 12.0f, C(255, 246, 195, 36));
    }

    Vector3 wPos[4] = { { -1.04f, 0.36f, 1.38f }, { 1.04f, 0.36f, 1.38f }, { -1.04f, 0.36f, -1.36f }, { 1.04f, 0.36f, -1.36f } };
    for (int i = 0; i < 4; i++) {
        rlPushMatrix();
        rlTranslatef(wPos[i].x, wPos[i].y, wPos[i].z);
        if (i < 2) rlRotatef(Deg(steer * 0.65f), 0.0f, 1.0f, 0.0f);
        rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
        DrawCylinder(Vector3{ 0, -0.16f, 0 }, 0.36f, 0.36f, 0.32f, 12, C(22, 24, 28));
        DrawCylinder(Vector3{ 0, -0.18f, 0 }, 0.22f, 0.22f, 0.36f, 10, C(175, 180, 188));
        rlPopMatrix();
    }
    rlPopMatrix();
}

static void DrawHelicopter3D(Vector3 pos, float yaw, float pitch, float roll, float rotorAngle) {
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(Deg(yaw), 0.0f, 1.0f, 0.0f);
    rlRotatef(Deg(pitch), 1.0f, 0.0f, 0.0f);
    rlRotatef(Deg(roll), 0.0f, 0.0f, 1.0f);

    DrawCylinderEx(Vector3{ -1.1f, 0.14f, -1.8f }, Vector3{ -1.1f, 0.14f, 2.0f }, 0.09f, 0.09f, 8, C(40, 44, 52));
    DrawCylinderEx(Vector3{  1.1f, 0.14f, -1.8f }, Vector3{  1.1f, 0.14f, 2.0f }, 0.09f, 0.09f, 8, C(40, 44, 52));
    DrawCylinderEx(Vector3{ -1.1f, 0.14f,  0.8f }, Vector3{ -0.7f, 0.85f,  0.8f }, 0.07f, 0.07f, 6, C(40, 44, 52));
    DrawCylinderEx(Vector3{  1.1f, 0.14f,  0.8f }, Vector3{  0.7f, 0.85f,  0.8f }, 0.07f, 0.07f, 6, C(40, 44, 52));
    DrawCylinderEx(Vector3{ -1.1f, 0.14f, -0.9f }, Vector3{ -0.7f, 0.85f, -0.9f }, 0.07f, 0.07f, 6, C(40, 44, 52));
    DrawCylinderEx(Vector3{  1.1f, 0.14f, -0.9f }, Vector3{  0.7f, 0.85f, -0.9f }, 0.07f, 0.07f, 6, C(40, 44, 52));

    DrawCube(Vector3{ 0.0f, 1.35f, 0.1f }, 2.15f, 1.35f, 3.65f, C(78, 84, 92));
    DrawCube(Vector3{ 0.0f, 1.32f, 2.05f }, 1.85f, 1.05f, 1.15f, C(28, 48, 66));
    DrawCube(Vector3{ 0.0f, 1.55f, -3.55f }, 0.48f, 0.50f, 4.10f, C(72, 78, 86));
    DrawCube(Vector3{ 0.0f, 2.15f, -5.45f }, 0.18f, 1.75f, 0.90f, C(92, 98, 108));
    DrawCylinder(Vector3{ 0.0f, 2.02f, 0.15f }, 0.18f, 0.22f, 0.65f, 10, C(35, 38, 44));

    rlPushMatrix();
    rlTranslatef(0.0f, 2.72f, 0.15f);
    rlRotatef(Deg(rotorAngle), 0.0f, 1.0f, 0.0f);
    DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, 8.6f, 0.05f, 0.26f, C(25, 28, 32, 220));
    DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, 0.26f, 0.05f, 8.6f, C(25, 28, 32, 220));
    DrawCylinder(Vector3{ 0.0f, 0.02f, 0.0f }, 4.2f, 4.2f, 0.02f, 24, C(200, 210, 220, 42));
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(0.26f, 2.25f, -5.45f);
    rlRotatef(Deg(rotorAngle * 2.5f), 1.0f, 0.0f, 0.0f);
    DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, 0.05f, 1.8f, 0.16f, C(25, 28, 32, 220));
    DrawCube(Vector3{ 0.0f, 0.0f, 0.0f }, 0.05f, 0.16f, 1.8f, C(25, 28, 32, 220));
    rlPopMatrix();
    rlPopMatrix();
}

static void DrawPerson3D(Vector3 pos, float yaw, float walkPhase, Color shirt, Color pants, bool holdingGun, WeaponType wep, bool aiming) {
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(Deg(yaw), 0.0f, 1.0f, 0.0f);
    float swing = std::sin(walkPhase) * 0.48f;
    DrawCylinder(Vector3{ 0.0f, 0.02f, 0.0f }, 0.42f, 0.42f, 0.02f, 10, C(0, 0, 0, 80));

    rlPushMatrix(); rlTranslatef(-0.14f, 0.78f, 0.0f); rlRotatef(Deg(swing), 1.0f, 0.0f, 0.0f); DrawCube(Vector3{ 0.0f, -0.36f, 0.0f }, 0.22f, 0.76f, 0.24f, pants); rlPopMatrix();
    rlPushMatrix(); rlTranslatef( 0.14f, 0.78f, 0.0f); rlRotatef(Deg(-swing), 1.0f, 0.0f, 0.0f); DrawCube(Vector3{ 0.0f, -0.36f, 0.0f }, 0.22f, 0.76f, 0.24f, pants); rlPopMatrix();

    DrawCube(Vector3{ 0.0f, 1.18f, 0.0f }, 0.56f, 0.78f, 0.30f, shirt);
    DrawSphere(Vector3{ 0.0f, 1.78f, 0.0f }, 0.21f, C(218, 178, 148));
    DrawCube(Vector3{ 0.0f, 1.92f, -0.04f }, 0.34f, 0.16f, 0.34f, C(28, 22, 18));

    rlPushMatrix(); rlTranslatef(-0.36f, 1.48f, 0.0f); rlRotatef(Deg(-swing * 0.65f), 1.0f, 0.0f, 0.0f); DrawCube(Vector3{ 0.0f, -0.28f, 0.0f }, 0.16f, 0.60f, 0.18f, shirt); rlPopMatrix();
    rlPushMatrix(); rlTranslatef( 0.36f, 1.48f, 0.0f);
    if (holdingGun && wep != WEP_FIST) {
        rlRotatef(aiming ? -90.0f : -55.0f, 1.0f, 0.0f, 0.0f);
        DrawCube(Vector3{ 0.0f, -0.26f, 0.0f }, 0.16f, 0.56f, 0.18f, shirt);
        if (wep == WEP_9MM) DrawCube(Vector3{ 0.0f, -0.58f, 0.06f }, 0.09f, 0.28f, 0.12f, C(35, 38, 44));
        else { DrawCube(Vector3{ 0.0f, -0.72f, 0.06f }, 0.10f, 0.72f, 0.14f, C(58, 42, 28)); DrawCube(Vector3{ 0.0f, -0.95f, 0.06f }, 0.06f, 0.36f, 0.06f, C(30, 32, 36)); }
    } else {
        rlRotatef(Deg(swing * 0.65f), 1.0f, 0.0f, 0.0f);
        DrawCube(Vector3{ 0.0f, -0.28f, 0.0f }, 0.16f, 0.60f, 0.18f, shirt);
    }
    rlPopMatrix();
    rlPopMatrix();
}

static void DrawPalmTree3D(const PalmDef& p, float time) {
    float sway = std::sin(time * 1.1f + p.x * 0.2f + p.z * 0.15f) * 0.18f;
    rlPushMatrix();
    rlTranslatef(p.x, 0.0f, p.z);
    rlRotatef(Deg(p.rot), 0.0f, 1.0f, 0.0f);
    Vector3 top{ p.lean + sway, p.height, 0.0f };
    DrawCylinderEx(Vector3{ 0.0f, 0.0f, 0.0f }, top, 0.34f, 0.18f, 8, C(118, 92, 68));
    for (int i = 0; i < 8; i++) {
        rlPushMatrix();
        rlTranslatef(top.x, top.y, top.z);
        rlRotatef(Deg(i * (6.2831853f / 8.0f)), 0.0f, 1.0f, 0.0f);
        rlRotatef(26.0f, 0.0f, 0.0f, 1.0f);
        DrawCube(Vector3{ 1.75f, 0.0f, 0.0f }, 3.4f, 0.08f, 0.56f, (i % 2 == 0) ? C(46, 118, 48) : C(62, 138, 54));
        rlPopMatrix();
    }
    rlPopMatrix();
}

static void DrawRedSuspensionBridge(float bz) {
    Color red = C(192, 54, 42), cable = C(145, 42, 34);
    DrawCube(Vector3{ 120.0f, 18.0f, bz }, 280.0f, 2.2f, 18.0f, C(58, 60, 66));
    float txs[2] = { 42.0f, 198.0f };
    for (float tx : txs) {
        DrawCube(Vector3{ tx, 42.0f, bz - 8.5f }, 4.5f, 84.0f, 4.5f, red);
        DrawCube(Vector3{ tx, 42.0f, bz + 8.5f }, 4.5f, 84.0f, 4.5f, red);
        DrawCube(Vector3{ tx, 78.0f, bz }, 4.0f, 3.2f, 19.0f, red);
        DrawCube(Vector3{ tx, 56.0f, bz }, 3.8f, 2.8f, 19.0f, red);
        DrawCube(Vector3{ tx, 34.0f, bz }, 3.8f, 2.8f, 19.0f, red);
    }
    for (float side : { -8.5f, 8.5f }) {
        for (int i = 0; i < 12; i++) {
            float t0 = (float)i / 12.0f, t1 = (float)(i + 1) / 12.0f;
            float x0 = LerpF(42.0f, 198.0f, t0), x1 = LerpF(42.0f, 198.0f, t1);
            float d0 = (t0 - 0.5f) * 2.0f, d1 = (t1 - 0.5f) * 2.0f;
            float y0 = 24.0f + 58.0f * d0 * d0, y1 = 24.0f + 58.0f * d1 * d1;
            DrawCylinderEx(Vector3{ x0, y0, bz + side }, Vector3{ x1, y1, bz + side }, 0.55f, 0.55f, 6, cable);
            DrawCylinderEx(Vector3{ x0, 19.0f, bz + side }, Vector3{ x0, y0, bz + side }, 0.16f, 0.16f, 4, cable);
        }
        DrawCylinderEx(Vector3{ -20.0f, 19.0f, bz + side }, Vector3{ 42.0f, 82.0f, bz + side }, 0.55f, 0.55f, 6, cable);
        DrawCylinderEx(Vector3{ 198.0f, 82.0f, bz + side }, Vector3{ 260.0f, 19.0f, bz + side }, 0.55f, 0.55f, 6, cable);
    }
}

static void DrawRadarMinimap(Vector2 c, float r, float px, float pz, float pyaw,
                             Vector3 carPos, Vector3 heliPos,
                             const std::vector<TrafficCar>& traffic,
                             const std::vector<NPC>& npcs, GameMode mode) {
    DrawCircleV(c, r + 4.0f, C(210, 224, 238, 190));
    DrawCircleV(c, r, C(46, 58, 72, 235));
    float s = r / 85.0f;
    auto WorldToMap = [&](float wx, float wz) -> Vector2 {
        float dx = (wx - px) * s, dz = (wz - pz) * s, d = std::sqrt(dx * dx + dz * dz);
        if (d > r - 6.0f) { dx *= (r - 6.0f) / d; dz *= (r - 6.0f) / d; }
        return Vector2{ c.x + dx, c.y + dz };
    };
    for (int iy = -10; iy <= 10; iy++)
        for (int ix = -10; ix <= 10; ix++) {
            float ox = ix * (r * 0.1f), oy = iy * (r * 0.1f);
            if (ox * ox + oy * oy > (r - 5.0f) * (r - 5.0f)) continue;
            float wx = px + ox / s;
            if (wx > OCEAN_START_X) DrawCircleV(Vector2{ c.x + ox, c.y + oy }, r * 0.08f, C(32, 118, 168, 190));
            else if (wx > BEACH_START_X) DrawCircleV(Vector2{ c.x + ox, c.y + oy }, r * 0.08f, C(195, 174, 130, 170));
            else if (std::fabs(wx - ROAD_CENTER_X) < ROAD_WIDTH * 0.5f) DrawCircleV(Vector2{ c.x + ox, c.y + oy }, r * 0.08f, C(110, 118, 128, 220));
        }
    for (const auto& n : npcs) if (n.alive && Dist2D(px, pz, n.x, n.z) < 82.0f) DrawCircleV(WorldToMap(n.x, n.z), 2.5f, C(140, 235, 145, 220));
    for (const auto& t : traffic) if (Dist2D(px, pz, t.x, t.z) < 84.0f) DrawCircleV(WorldToMap(t.x, t.z), t.isPolice ? 3.8f : 2.8f, t.isPolice ? C(70, 150, 255) : C(230, 230, 235, 200));
    if (mode != MODE_DRIVE) DrawCircleV(WorldToMap(carPos.x, carPos.z), 4.5f, C(245, 198, 65));
    if (mode != MODE_FLY)   DrawCircleV(WorldToMap(heliPos.x, heliPos.z), 4.8f, C(88, 220, 255));
    DrawCircleV(Vector2{ c.x - r * 0.68f, c.y - r * 0.68f }, 10.0f, C(20, 24, 32, 230));
    DrawText("N", (int)(c.x - r * 0.68f - 4), (int)(c.y - r * 0.68f - 5), 11, WHITE);
    float fx = std::sin(pyaw), fz = std::cos(pyaw);
    Vector2 tip{ c.x + fx * 9.0f, c.y + fz * 9.0f };
    Vector2 lft{ c.x - fx * 6.0f - fz * 6.0f, c.y - fz * 6.0f + fx * 6.0f };
    Vector2 rgt{ c.x - fx * 6.0f + fz * 6.0f, c.y - fz * 6.0f - fx * 6.0f };
    DrawTriangle(tip, lft, rgt, WHITE);
    DrawTriangle(tip, rgt, lft, WHITE);
    DrawRing(c, r - 2.5f, r, 0.0f, 360.0f, 40, C(235, 242, 250, 210));
}

static void DrawSplashScreen(int sw, int sh, float timer) {
    ClearBackground(C(10, 11, 14));
    Vector2 center{ sw * 0.5f, sh * 0.44f };
    float r = std::min(sw, sh) * 0.21f;
    DrawCircleGradient((int)center.x, (int)center.y, r * 1.45f, C(212, 168, 66, 38), C(10, 11, 14, 0));
    DrawPoly(center, 6, r, 30.0f, C(18, 20, 26));
    DrawPolyLinesEx(center, 6, r, 30.0f, 5.0f, C(224, 178, 68));
    DrawPolyLinesEx(center, 6, r * 0.86f, 30.0f, 2.0f, C(224, 178, 68, 120));
    int titleSz = (int)(r * 0.31f), subSz = (int)(r * 0.16f);
    DrawText("THE M.Kz", (int)(center.x - MeasureText("THE M.Kz", titleSz) * 0.5f), (int)(center.y - titleSz * 0.65f), titleSz, C(240, 198, 86));
    DrawText("STUDIO",   (int)(center.x - MeasureText("STUDIO", subSz) * 0.5f), (int)(center.y + titleSz * 0.40f), subSz, C(195, 198, 208));
    float barW = std::min(sw * 0.46f, 440.0f), barH = 8.0f, bx = sw * 0.5f - barW * 0.5f, by = sh * 0.78f;
    DrawRectangleRounded(Rectangle{ bx, by, barW, barH }, 0.5f, 6, C(40, 44, 54));
    DrawRectangleRounded(Rectangle{ bx, by, barW * ClampF(timer / SPLASH_DURATION, 0.0f, 1.0f), barH }, 0.5f, 6, C(228, 182, 68));
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "SF Vice City 3D");
    SetTargetFPS(60);

    Texture2D texRoad = MakeAsphaltTexture(), texSand = MakeSandTexture(), texOcean = MakeOceanTexture();
    Texture2D texBldgD1 = MakeBuildingTexture(true, false), texBldgD2 = MakeBuildingTexture(false, false);
    Texture2D texBldgN1 = MakeBuildingTexture(true, true),  texBldgN2 = MakeBuildingTexture(false, true);

    Model roadMod = LoadModelFromMesh(GenMeshPlane(ROAD_WIDTH, 1600.0f, 1, 1));
    Model sandMod = LoadModelFromMesh(GenMeshPlane(42.0f, 1600.0f, 1, 1));
    Model oceanMod = LoadModelFromMesh(GenMeshPlane(900.0f, 1800.0f, 1, 1));
    roadMod.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texRoad;
    sandMod.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texSand;
    oceanMod.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texOcean;

    Model bldgMod1 = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    Model bldgMod2 = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    bldgMod1.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texBldgD1;
    bldgMod2.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = texBldgD2;

    std::vector<BuildingDef> buildings;
    for (int i = -14; i <= 14; i++) {
        float bz = i * 28.0f;
        float h1 = 18.0f + (float)((std::abs(i * 19 + 7) % 38)), w1 = 14.0f + (float)(std::abs(i * 5) % 8), d1 = 16.0f + (float)(std::abs(i * 7) % 8);
        buildings.push_back(BuildingDef{ -22.0f - w1 * 0.5f, bz, w1, h1, d1, std::abs(i) % 2, WHITE, false });
        float h2 = 28.0f + (float)((std::abs(i * 23 + 11) % 62)), w2 = 18.0f + (float)(std::abs(i * 3) % 10), d2 = 18.0f + (float)(std::abs(i * 9) % 10);
        buildings.push_back(BuildingDef{ -54.0f - w2 * 0.5f, bz + 8.0f, w2, h2, d2, (std::abs(i) + 1) % 2, C(238, 240, 244), false });
    }
    buildings.push_back(BuildingDef{ -95.0f, -135.0f, 22.0f, 92.0f, 22.0f, 0, C(225, 222, 212), true });

    std::vector<PalmDef> palms;
    for (int i = -24; i <= 24; i++) {
        float pz = i * 16.0f;
        palms.push_back(PalmDef{ 15.8f, pz, 9.5f + (float)(std::abs(i) % 4) * 1.1f, (i % 2 == 0) ? 0.6f : -0.5f, (float)(i * 1.3f) });
        if (i % 2 == 0) palms.push_back(PalmDef{ -10.5f, pz + 7.0f, 10.0f + (float)(std::abs(i) % 3) * 1.2f, 0.4f, (float)(i * 2.1f) });
    }

    std::vector<TrafficCar> traffic;
    Color tCols[5] = { C(196, 62, 56), C(222, 226, 232), C(64, 92, 138), C(86, 92, 98), C(56, 138, 96) };
    for (int i = 0; i < 10; i++) {
        int lane = (i % 2 == 0) ? -1 : 1;
        bool isPol = (i == 3 || i == 8);
        traffic.push_back(TrafficCar{ lane * 4.4f, -160.0f + i * 36.0f, (lane > 0) ? 0.0f : 3.14159265f, 13.0f + (i % 3) * 2.5f, 13.0f + (i % 3) * 2.5f, lane, isPol, isPol ? C(32, 36, 46) : tCols[i % 5], 0.0f });
    }

    std::vector<NPC> npcs;
    Color shirts[5] = { C(212, 82, 92), C(72, 148, 212), C(230, 192, 74), C(88, 178, 118), C(225, 225, 232) };
    for (int i = 0; i < 14; i++) {
        npcs.push_back(NPC{ 11.4f + (i % 3) * 1.4f, -90.0f + i * 16.0f, (i % 2 == 0) ? 1.0f : -1.0f, 1.6f + (i % 4) * 0.3f, (float)i * 0.9f, shirts[i % 5], C(46, 56, 74), 100.0f, true, 0.0f });
    }

    float splashTimer = 0.0f, gameTime = 0.0f, dayClock = (16.5f / 24.0f) * DAY_DURATION_SEC;
    GameMode mode = MODE_WALK; GameCamMode camMode = CAM_CHASE; WeaponType weapon = WEP_9MM;
    int ammo[WEP_COUNT] = { -1, 180, 300 };

    Vector3 playerPos{ WALK_SIDE_X, 0.0f, -6.0f };
    float playerYaw = 3.14159265f, walkPhase = 0.0f, hp = 100.0f, armor = 85.0f, wantedCooldown = 0.0f, fireCooldown = 0.0f, recoilKick = 0.0f;
    int wantedStars = 0, money = 2500;
    bool running = false, aiming = false, phoneOpen = false;

    Vector3 carPos{ 4.2f, 0.0f, 8.0f };
    float carYaw = 0.0f, carSpeed = 0.0f, carSteer = 0.0f, carRoll = 0.0f, carPitch = 0.0f;
    bool carBraking = false;

    Vector3 heliPos{ HELIPAD_X, 0.0f, HELIPAD_Z };
    float heliYaw = -0.8f, heliPitch = 0.0f, heliRoll = 0.0f, heliHorizSpeed = 0.0f, heliVertSpeed = 0.0f, rotorAngle = 0.0f, rotorRPM = 0.0f;

    std::vector<Particle> particles;
    std::vector<Tracer> tracers;

    Camera3D cam{}; cam.up = Vector3{ 0.0f, 1.0f, 0.0f }; cam.fovy = 58.0f; cam.projection = CAMERA_PERSPECTIVE;
    TouchInput touch;
    EdgeButton btnDoor, btnCam, btnPhone, btnGun, btnAimToggle, btnRunToggle, btnClosePhone, btnReset;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime(); if (dt > 0.05f) dt = 0.05f;
        int sw = GetScreenWidth(), sh = GetScreenHeight();
        gameTime += dt; touch.Update();

        if (splashTimer < SPLASH_DURATION) {
            splashTimer += dt;
            BeginDrawing(); DrawSplashScreen(sw, sh, splashTimer); EndDrawing();
            continue;
        }

        dayClock += dt; if (dayClock >= DAY_DURATION_SEC) dayClock -= DAY_DURATION_SEC;
        float hour = (dayClock / DAY_DURATION_SEC) * 24.0f;
        float sunHeight = std::sin(((hour - 6.0f) / 24.0f) * 6.2831853f);
        float nightFactor = ClampF((-sunHeight + 0.12f) / 0.45f, 0.0f, 1.0f);
        float sunsetFactor = ClampF(1.0f - std::fabs(sunHeight - 0.12f) * 3.8f, 0.0f, 1.0f) * (1.0f - nightFactor * 0.5f);
        bool nightMode = nightFactor > 0.45f;
        Color skyCol = LerpC(LerpC(C(116, 174, 224), C(244, 172, 118), sunsetFactor), C(14, 20, 38), nightFactor);

        bldgMod1.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = nightMode ? texBldgN1 : texBldgD1;
        bldgMod2.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = nightMode ? texBldgN2 : texBldgD2;

        float uiScale = ClampF((float)sh / 720.0f, 0.72f, 1.25f);
        float mapR = 66.0f * uiScale;
        Vector2 mapC{ 26.0f * uiScale + mapR, 22.0f * uiScale + mapR };
        Rectangle camRect{ (float)sw - 106.0f * uiScale, 20.0f * uiScale, 84.0f * uiScale, 36.0f * uiScale };
        Rectangle phoneRect{ (float)sw - 196.0f * uiScale, 20.0f * uiScale, 80.0f * uiScale, 36.0f * uiScale };

        float joyR = 68.0f * uiScale;
        Vector2 joyC{ 38.0f * uiScale + joyR, (float)sh - 34.0f * uiScale - joyR };
        float aimR = 52.0f * uiScale;
        Vector2 aimC{ (float)sw - 42.0f * uiScale - aimR, (float)sh - 36.0f * uiScale - aimR };
        float gunR = 38.0f * uiScale;
        Vector2 gunC{ aimC.x - 108.0f * uiScale, aimC.y + 8.0f * uiScale };
        float runR = 38.0f * uiScale;
        Vector2 runC{ aimC.x - 14.0f * uiScale, aimC.y - 114.0f * uiScale };

        float steerR = 46.0f * uiScale;
        Vector2 steerLC{ 40.0f * uiScale + steerR, (float)sh - 40.0f * uiScale - steerR };
        Vector2 steerRC{ steerLC.x + steerR * 2.35f, steerLC.y };
        Rectangle brakeRect{ (float)sw - 196.0f * uiScale, (float)sh - 134.0f * uiScale, 74.0f * uiScale, 96.0f * uiScale };
        Rectangle gasRect  { (float)sw - 104.0f * uiScale, (float)sh - 178.0f * uiScale, 68.0f * uiScale, 140.0f * uiScale };
        Vector2 flyJoyLC{ 42.0f * uiScale + joyR, (float)sh - 34.0f * uiScale - joyR };
        Vector2 flyJoyRC{ (float)sw - 42.0f * uiScale - joyR, (float)sh - 34.0f * uiScale - joyR };

        float nearCarDist = Dist2D(playerPos.x, playerPos.z, carPos.x, carPos.z);
        float nearHeliDist = Dist2D(playerPos.x, playerPos.z, heliPos.x, heliPos.z);
        bool showDoorBtn = (mode == MODE_DRIVE || mode == MODE_FLY || nearCarDist < 7.2f || nearHeliDist < 9.0f);
        float doorR = 36.0f * uiScale;
        Vector2 doorC = (mode == MODE_DRIVE) ? Vector2{ (float)sw - 68.0f * uiScale, (float)sh - 232.0f * uiScale }
                      : (mode == MODE_FLY ? Vector2{ (float)sw - 68.0f * uiScale, (float)sh - 210.0f * uiScale }
                                          : Vector2{ aimC.x - 108.0f * uiScale, aimC.y - 108.0f * uiScale });

        if (btnCam.JustPressed(touch.DownInRect(camRect) || IsKeyPressed(KEY_C))) camMode = (GameCamMode)((camMode + 1) % CAM_COUNT);
        if (mode == MODE_WALK) { if (btnPhone.JustPressed(touch.DownInRect(phoneRect) || IsKeyPressed(KEY_P))) phoneOpen = !phoneOpen; }
        else phoneOpen = false;

        if (showDoorBtn && !phoneOpen && btnDoor.JustPressed(touch.DownInCircle(doorC, doorR + 6.0f) || IsKeyPressed(KEY_E) || IsKeyPressed(KEY_F))) {
            if (mode == MODE_WALK) {
                if (nearHeliDist < 9.0f && nearHeliDist <= nearCarDist) { mode = MODE_FLY; aiming = false; running = false; }
                else if (nearCarDist < 7.2f) { mode = MODE_DRIVE; aiming = false; running = false; }
            } else if (mode == MODE_DRIVE) {
                mode = MODE_WALK; playerPos = Vector3{ carPos.x + std::cos(carYaw) * 2.6f, 0.0f, carPos.z - std::sin(carYaw) * 2.6f }; playerYaw = carYaw;
            } else {
                mode = MODE_WALK; playerPos = Vector3{ heliPos.x + std::cos(heliYaw) * 3.2f, 0.0f, heliPos.z - std::sin(heliYaw) * 3.2f };
                heliPos.y = 0.0f; heliVertSpeed = 0.0f; heliHorizSpeed = 0.0f;
            }
        }

        if (phoneOpen && mode == MODE_WALK) {
            Rectangle closeR{ (float)sw * 0.5f - 110.0f, (float)sh * 0.5f + 132.0f, 220.0f, 44.0f };
            Rectangle rstR  { (float)sw * 0.5f - 110.0f, (float)sh * 0.5f + 78.0f,  220.0f, 44.0f };
            if (btnClosePhone.JustPressed(touch.DownInRect(closeR))) phoneOpen = false;
            if (btnReset.JustPressed(touch.DownInRect(rstR))) {
                playerPos = Vector3{ WALK_SIDE_X, 0.0f, -6.0f }; carPos = Vector3{ 4.2f, 0.0f, 8.0f }; carSpeed = 0.0f;
                heliPos = Vector3{ HELIPAD_X, 0.0f, HELIPAD_Z }; phoneOpen = false;
            }
        }

        fireCooldown = std::max(0.0f, fireCooldown - dt);
        recoilKick = LerpF(recoilKick, 0.0f, dt * 10.0f);
        if (wantedStars > 0) { wantedCooldown -= dt; if (wantedCooldown <= 0.0f) { wantedStars--; wantedCooldown = 18.0f; } }

        if (mode == MODE_WALK && !phoneOpen) {
            if (btnGun.JustPressed(touch.DownInCircle(gunC, gunR + 6.0f) || IsKeyPressed(KEY_G))) weapon = (WeaponType)((weapon + 1) % WEP_COUNT);
            if (btnRunToggle.JustPressed(touch.DownInCircle(runC, runR + 6.0f) || IsKeyPressed(KEY_LEFT_SHIFT))) running = !running;
            bool aimPressed = touch.DownInCircle(aimC, aimR + 6.0f) || IsKeyDown(KEY_SPACE);
            if (btnAimToggle.JustPressed(aimPressed)) aiming = true;

            if (aimPressed && fireCooldown <= 0.0f) {
                if ((weapon == WEP_9MM && ammo[WEP_9MM] > 0) || (weapon == WEP_AK47 && ammo[WEP_AK47] > 0)) {
                    bool isAK = (weapon == WEP_AK47);
                    ammo[weapon]--; fireCooldown = isAK ? 0.10f : 0.24f; recoilKick = isAK ? 0.042f : 0.035f;
                    Vector3 start{ playerPos.x, 1.48f, playerPos.z }, dir{ std::sin(playerYaw), 0.0f, std::cos(playerYaw) };
                    tracers.push_back(Tracer{ start, Vector3{ start.x + dir.x * (isAK ? 75.0f : 65.0f), 1.48f, start.z + dir.z * (isAK ? 75.0f : 65.0f) }, isAK ? 0.06f : 0.08f, isAK ? C(255, 200, 90) : C(255, 224, 120) });
                    for (auto& n : npcs) {
                        if (!n.alive) continue;
                        float dx = n.x - playerPos.x, dz = n.z - playerPos.z, proj = dx * dir.x + dz * dir.z;
                        if (proj > 0.5f && proj < (isAK ? 68.0f : 55.0f) && std::fabs(dx * (-dir.z) + dz * dir.x) < 1.1f) {
                            n.hp -= (isAK ? 38.0f : 50.0f); n.hitFlash = 0.18f;
                            if (n.hp <= 0.0f) { n.alive = false; money += (isAK ? 100 : 75); wantedStars = std::min(5, wantedStars + 1); wantedCooldown = 28.0f; }
                            break;
                        }
                    }
                } else if (weapon == WEP_FIST) {
                    fireCooldown = 0.42f;
                    for (auto& n : npcs) if (n.alive && Dist2D(playerPos.x, playerPos.z, n.x, n.z) < 2.6f) { n.hp -= 34.0f; n.hitFlash = 0.2f; if (n.hp <= 0.0f) { n.alive = false; money += 40; } }
                }
            }

            Vector2 joyPos = joyC; float mx = 0.0f, mz = 0.0f;
            if (touch.DownInCircle(joyC, joyR + 28.0f, &joyPos)) {
                float dx = joyPos.x - joyC.x, dy = joyPos.y - joyC.y, len = std::sqrt(dx * dx + dy * dy);
                if (len > 6.0f) { float mag = ClampF(len / joyR, 0.0f, 1.0f); mx = (dx / len) * mag; mz = (dy / len) * mag; }
            }
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) mz -= 1.0f;
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) mz += 1.0f;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) mx -= 1.0f;
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) mx += 1.0f;
            float moveLen = std::sqrt(mx * mx + mz * mz);
            if (moveLen > 0.05f) {
                mx /= std::max(1.0f, moveLen); mz /= std::max(1.0f, moveLen);
                float spd = running ? 9.8f : (aiming ? 3.8f : 5.4f);
                float fwdX = std::sin(playerYaw), fwdZ = std::cos(playerYaw), rgtX = -fwdZ, rgtZ = fwdX;
                playerPos.x += (fwdX * (-mz) + rgtX * mx) * spd * dt;
                playerPos.z += (fwdZ * (-mz) + rgtZ * mx) * spd * dt;
                if (std::fabs(mx) > 0.08f) playerYaw = WrapAngle(playerYaw - mx * (aiming ? 1.2f : 1.9f) * dt);
                walkPhase += dt * (running ? 14.0f : 9.0f);
            } else walkPhase = LerpF(walkPhase, 0.0f, dt * 8.0f);
            playerPos.x = ClampF(playerPos.x, -21.0f, OCEAN_START_X - 1.5f);
            playerPos.z = ClampF(playerPos.z, -WORLD_HALF, WORLD_HALF);
            playerPos.y = 0.0f;
            rotorRPM = LerpF(rotorRPM, 0.0f, dt * 0.8f); rotorAngle += rotorRPM * dt;
        } else if (mode == MODE_DRIVE) {
            bool gas = touch.DownInRect(gasRect) || IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
            bool brake = touch.DownInRect(brakeRect) || IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
            bool left = touch.DownInCircle(steerLC, steerR + 10.0f) || IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
            bool right = touch.DownInCircle(steerRC, steerR + 10.0f) || IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
            carBraking = brake && carSpeed > 0.5f;
            carSteer = LerpF(carSteer, (left ? 1.0f : 0.0f) - (right ? 1.0f : 0.0f), dt * 7.5f);
            if (gas) { carSpeed += 22.0f * dt; carPitch = LerpF(carPitch, -0.045f, dt * 6.0f); }
            else if (brake) { carSpeed -= (carSpeed > 0.0f ? 32.0f : 14.0f) * dt; carPitch = LerpF(carPitch, 0.05f, dt * 7.0f); }
            else { carSpeed *= (1.0f - 0.85f * dt); carPitch = LerpF(carPitch, 0.0f, dt * 5.0f); }
            carSpeed = ClampF(carSpeed, -14.0f, 52.0f);
            if (std::fabs(carSpeed) > 0.3f) carYaw = WrapAngle(carYaw + carSteer * ClampF(std::fabs(carSpeed) / 14.0f, 0.25f, 1.0f) * 2.1f * ((carSpeed >= 0.0f) ? 1.0f : -1.0f) * dt);
            carRoll = LerpF(carRoll, -carSteer * ClampF(std::fabs(carSpeed) / 28.0f, 0.0f, 1.0f) * 0.11f, dt * 6.0f);
            carPos.x = ClampF(carPos.x + std::sin(carYaw) * carSpeed * dt, -21.0f, OCEAN_START_X - 2.0f);
            carPos.z = ClampF(carPos.z + std::cos(carYaw) * carSpeed * dt, -WORLD_HALF, WORLD_HALF);
            playerPos = carPos;
            if ((std::fabs(carSteer) > 0.55f && std::fabs(carSpeed) > 16.0f) || (carBraking && carSpeed > 12.0f))
                particles.push_back(Particle{ Vector3{ carPos.x - std::sin(carYaw) * 2.0f, 0.22f, carPos.z - std::cos(carYaw) * 2.0f }, Vector3{ (float)((rand() % 20) - 10) * 0.12f, 0.9f, (float)((rand() % 20) - 10) * 0.12f }, 0.55f, 0.55f, 0.45f, C(215, 218, 224, 150) });
            for (auto& t : traffic) if (Dist2D(carPos.x, carPos.z, t.x, t.z) < 3.6f) { carSpeed *= -0.35f; if (t.isPolice && wantedStars < 2) { wantedStars = 2; wantedCooldown = 30.0f; } }
            rotorRPM = LerpF(rotorRPM, 0.0f, dt * 0.8f); rotorAngle += rotorRPM * dt;
        } else {
            rotorRPM = LerpF(rotorRPM, 24.0f, dt * 2.2f); rotorAngle += rotorRPM * dt;
            Vector2 lPos = flyJoyLC, rPos = flyJoyRC; float lx = 0.0f, ly = 0.0f, rx = 0.0f, ry = 0.0f;
            if (touch.DownInCircle(flyJoyLC, joyR + 28.0f, &lPos)) { lx = ClampF((lPos.x - flyJoyLC.x) / joyR, -1.0f, 1.0f); ly = ClampF((lPos.y - flyJoyLC.y) / joyR, -1.0f, 1.0f); }
            if (touch.DownInCircle(flyJoyRC, joyR + 28.0f, &rPos)) { rx = ClampF((rPos.x - flyJoyRC.x) / joyR, -1.0f, 1.0f); ry = ClampF((rPos.y - flyJoyRC.y) / joyR, -1.0f, 1.0f); }
            if (IsKeyDown(KEY_A)) lx -= 1.0f; if (IsKeyDown(KEY_D)) lx += 1.0f;
            if (IsKeyDown(KEY_W)) ly -= 1.0f; if (IsKeyDown(KEY_S)) ly += 1.0f;
            if (IsKeyDown(KEY_UP)) ry -= 1.0f; if (IsKeyDown(KEY_DOWN)) ry += 1.0f;
            heliYaw = WrapAngle(heliYaw - lx * 1.45f * dt);
            heliHorizSpeed = LerpF(heliHorizSpeed, -ly * 32.0f, dt * 2.8f);
            heliVertSpeed  = LerpF(heliVertSpeed,  -ry * 14.0f, dt * 3.0f);
            heliPitch = LerpF(heliPitch, ClampF(heliHorizSpeed * 0.008f, -0.26f, 0.26f), dt * 4.0f);
            heliRoll  = LerpF(heliRoll, -lx * 0.28f - rx * 0.14f, dt * 4.0f);
            heliPos.x += (std::sin(heliYaw) * heliHorizSpeed + std::cos(heliYaw) * rx * 10.0f) * dt;
            heliPos.z += (std::cos(heliYaw) * heliHorizSpeed - std::sin(heliYaw) * rx * 10.0f) * dt;
            heliPos.y = ClampF(heliPos.y + heliVertSpeed * dt, 0.0f, 195.0f);
            playerPos = heliPos;
        }

        for (auto& t : traffic) {
            t.z += (t.lane > 0 ? 1.0f : -1.0f) * t.speed * dt;
            if (t.z > playerPos.z + 240.0f) t.z = playerPos.z - 220.0f;
            if (t.z < playerPos.z - 240.0f) t.z = playerPos.z + 220.0f;
        }
        for (auto& n : npcs) {
            if (!n.alive) continue;
            n.hitFlash = std::max(0.0f, n.hitFlash - dt); n.z += n.dir * n.speed * dt; n.phase += dt * 6.5f;
            if (n.z > playerPos.z + 120.0f) n.z = playerPos.z - 110.0f;
            if (n.z < playerPos.z - 120.0f) n.z = playerPos.z + 110.0f;
        }
        for (int i = (int)particles.size() - 1; i >= 0; i--) {
            particles[i].life -= dt; particles[i].pos.x += particles[i].vel.x * dt; particles[i].pos.y += particles[i].vel.y * dt; particles[i].pos.z += particles[i].vel.z * dt; particles[i].size += dt * 0.9f;
            if (particles[i].life <= 0.0f) particles.erase(particles.begin() + i);
        }
        for (int i = (int)tracers.size() - 1; i >= 0; i--) { tracers[i].life -= dt; if (tracers[i].life <= 0.0f) tracers.erase(tracers.begin() + i); }

        if (mode == MODE_WALK) {
            float fx = std::sin(playerYaw), fz = std::cos(playerYaw), rx = -fz, rz = fx;
            if (aiming) { cam.fovy = LerpF(cam.fovy, 42.0f, dt * 8.0f); cam.position = Vector3{ playerPos.x - fx * 3.4f + rx * 0.85f, 2.05f + recoilKick, playerPos.z - fz * 3.4f + rz * 0.85f }; cam.target = Vector3{ playerPos.x + fx * 18.0f + rx * 0.35f, 1.55f + recoilKick * 2.0f, playerPos.z + fz * 18.0f + rz * 0.35f }; }
            else { cam.fovy = LerpF(cam.fovy, 58.0f, dt * 6.0f); float d = (camMode == CAM_CLOSE) ? 4.4f : (camMode == CAM_DRONE ? 18.0f : 6.8f), h = (camMode == CAM_CLOSE) ? 2.5f : (camMode == CAM_DRONE ? 11.5f : 3.4f); cam.position = Vector3{ playerPos.x - fx * d, h, playerPos.z - fz * d }; cam.target = Vector3{ playerPos.x + fx * 4.0f, 1.4f, playerPos.z + fz * 4.0f }; }
        } else if (mode == MODE_DRIVE) {
            cam.fovy = LerpF(cam.fovy, 60.0f + std::fabs(carSpeed) * 0.16f, dt * 5.0f);
            float fx = std::sin(carYaw), fz = std::cos(carYaw), rx = -fz, rz = fx;
            switch (camMode) {
                case CAM_CLOSE: cam.position = Vector3{ carPos.x - fx * 6.2f, 2.6f, carPos.z - fz * 6.2f }; cam.target = Vector3{ carPos.x + fx * 6.0f, 1.2f, carPos.z + fz * 6.0f }; break;
                case CAM_HOOD:  cam.position = Vector3{ carPos.x + fx * 0.8f, 1.65f, carPos.z + fz * 0.8f }; cam.target = Vector3{ carPos.x + fx * 18.0f, 1.2f, carPos.z + fz * 18.0f }; break;
                case CAM_SIDE:  cam.position = Vector3{ carPos.x + rx * 7.8f, 2.5f, carPos.z + rz * 7.8f }; cam.target = Vector3{ carPos.x, 1.0f, carPos.z }; break;
                case CAM_DRONE: cam.position = Vector3{ carPos.x - fx * 16.0f, 14.0f, carPos.z - fz * 16.0f }; cam.target = Vector3{ carPos.x + fx * 6.0f, 1.0f, carPos.z + fz * 6.0f }; break;
                default:        cam.position = Vector3{ carPos.x - fx * 8.8f, 3.6f, carPos.z - fz * 8.8f }; cam.target = Vector3{ carPos.x + fx * 7.0f, 1.2f, carPos.z + fz * 7.0f }; break;
            }
        } else {
            cam.fovy = LerpF(cam.fovy, 60.0f, dt * 4.0f);
            float fx = std::sin(heliYaw), fz = std::cos(heliYaw), d = (camMode == CAM_CLOSE) ? 10.5f : (camMode == CAM_DRONE ? 24.0f : 14.5f), h = (camMode == CAM_CLOSE) ? 4.2f : (camMode == CAM_DRONE ? 12.0f : 5.6f);
            cam.position = Vector3{ heliPos.x - fx * d, heliPos.y + h, heliPos.z - fz * d }; cam.target = Vector3{ heliPos.x + fx * 6.0f, heliPos.y + 1.4f, heliPos.z + fz * 6.0f };
        }
        cam.position.x = std::max(cam.position.x, -21.0f);

        BeginDrawing();
        ClearBackground(skyCol);
        BeginMode3D(cam);
            float chunkZ = std::floor(playerPos.z / 200.0f) * 200.0f;
            DrawModel(roadMod, Vector3{ ROAD_CENTER_X, 0.0f, chunkZ }, 1.0f, WHITE);
            DrawModel(sandMod, Vector3{ 37.5f, -0.04f, chunkZ }, 1.0f, WHITE);
            DrawModel(oceanMod, Vector3{ OCEAN_START_X + 450.0f, -0.22f, chunkZ }, 1.0f, WHITE);
            DrawCube(Vector3{ 12.5f, 0.08f, chunkZ }, 7.0f, 0.16f, 1600.0f, C(196, 192, 184));
            DrawCube(Vector3{ 16.2f, 0.42f, chunkZ }, 0.8f, 0.84f, 1600.0f, C(208, 204, 196));
            DrawCylinder(Vector3{ HELIPAD_X, 0.08f, HELIPAD_Z }, 6.8f, 6.8f, 0.12f, 24, C(68, 72, 80));
            DrawCylinder(Vector3{ HELIPAD_X, 0.15f, HELIPAD_Z }, 5.6f, 5.6f, 0.04f, 24, C(236, 196, 62));
            DrawCylinder(Vector3{ HELIPAD_X, 0.16f, HELIPAD_Z }, 5.0f, 5.0f, 0.04f, 24, C(68, 72, 80));
            DrawCube(Vector3{ HELIPAD_X - 1.4f, 0.18f, HELIPAD_Z }, 0.45f, 0.04f, 3.8f, C(240, 242, 246));
            DrawCube(Vector3{ HELIPAD_X + 1.4f, 0.18f, HELIPAD_Z }, 0.45f, 0.04f, 3.8f, C(240, 242, 246));
            DrawCube(Vector3{ HELIPAD_X, 0.18f, HELIPAD_Z }, 2.8f, 0.04f, 0.45f, C(240, 242, 246));
            for (const auto& b : buildings) {
                if (b.pyramid) DrawCylinder(Vector3{ b.x, 0.0f, b.z }, b.w * 0.72f, 0.8f, b.h, 4, b.tint);
                else DrawModelEx((b.texType == 0) ? bldgMod1 : bldgMod2, Vector3{ b.x, b.h * 0.5f, b.z }, Vector3{ 0, 1, 0 }, 0.0f, Vector3{ b.w, b.h, b.d }, b.tint);
            }
            DrawRedSuspensionBridge(BRIDGE_Z);
            for (const auto& p : palms) if (std::fabs(p.z - playerPos.z) < 280.0f) DrawPalmTree3D(p, gameTime);
            for (int i = -14; i <= 14; i++) {
                float lz = chunkZ + i * 24.0f;
                DrawCylinder(Vector3{ 9.4f, 0.0f, lz }, 0.10f, 0.07f, 6.2f, 6, C(48, 52, 58));
                DrawSphere(Vector3{ 9.4f, 6.4f, lz }, 0.28f, nightMode ? C(255, 232, 165) : C(215, 222, 232));
            }
            DrawSphere(Vector3{ 110.0f, std::max(18.0f, 38.0f + sunHeight * 110.0f), playerPos.z - 280.0f }, 18.0f, nightMode ? C(225, 236, 255) : C(255, 224, 152));
            for (const auto& t : traffic) DrawSportsCar3D(Vector3{ t.x, 0.0f, t.z }, t.yaw, 0.0f, 0.0f, 0.0f, t.body, nightMode, false, t.isPolice, gameTime);
            for (const auto& n : npcs) if (n.alive) DrawPerson3D(Vector3{ n.x, 0.0f, n.z }, (n.dir > 0.0f) ? 0.0f : 3.14159265f, n.phase, (n.hitFlash > 0.0f) ? RED : n.shirt, n.pants, false, WEP_FIST, false);
            DrawSportsCar3D(carPos, carYaw, carSteer, carRoll, carPitch, C(212, 168, 52), nightMode, carBraking, false, gameTime);
            DrawHelicopter3D(heliPos, heliYaw, heliPitch, heliRoll, rotorAngle);
            if (mode == MODE_WALK) DrawPerson3D(playerPos, playerYaw, walkPhase, C(218, 222, 228), C(38, 48, 66), true, weapon, aiming);
            for (const auto& pt : particles) { float a = ClampF(pt.life / pt.maxLife, 0.0f, 1.0f); DrawSphere(pt.pos, pt.size, C(pt.col.r, pt.col.g, pt.col.b, (unsigned char)(pt.col.a * a))); }
            for (const auto& tr : tracers) DrawLine3D(tr.a, tr.b, tr.col);
        EndMode3D();

        DrawRadarMinimap(mapC, mapR, playerPos.x, playerPos.z, (mode == MODE_DRIVE ? carYaw : (mode == MODE_FLY ? heliYaw : playerYaw)), carPos, heliPos, traffic, npcs, mode);
        const char* camNames[CAM_COUNT] = { "CAM 1", "CAM 2", "CAM 3", "CAM 4", "CAM 5" };
        DrawPillBox(camRect, 0.45f, C(16, 22, 32, 195), C(220, 232, 246, 175), 1.8f);
        DrawText(camNames[camMode], (int)(camRect.x + 16.0f * uiScale), (int)(camRect.y + 10.0f * uiScale), (int)(16 * uiScale), WHITE);

        if (mode == MODE_WALK) {
            DrawPillBox(phoneRect, 0.45f, C(16, 22, 32, 195), C(120, 210, 255, 190), 1.8f);
            DrawText("OS", (int)(phoneRect.x + 28.0f * uiScale), (int)(phoneRect.y + 10.0f * uiScale), (int)(16 * uiScale), C(132, 224, 255));
            float barW = 165.0f * uiScale, barH = 12.0f * uiScale, bx = (float)sw - 26.0f * uiScale - barW, by1 = 72.0f * uiScale, by2 = by1 + 26.0f * uiScale;
            DrawHeartIcon(Vector2{ bx - 18.0f * uiScale, by1 + barH * 0.5f }, 14.0f * uiScale, C(240, 96, 118));
            DrawRectangleRounded(Rectangle{ bx, by1, barW, barH }, 0.5f, 6, C(24, 30, 40, 210));
            DrawRectangleRounded(Rectangle{ bx, by1, barW * (hp / 100.0f), barH }, 0.5f, 6, C(240, 96, 118));
            DrawPlusIcon(Vector2{ bx - 18.0f * uiScale, by2 + barH * 0.5f }, 14.0f * uiScale, C(96, 216, 208));
            DrawRectangleRounded(Rectangle{ bx, by2, barW, barH }, 0.5f, 6, C(24, 30, 40, 210));
            DrawRectangleRounded(Rectangle{ bx, by2, barW * (armor / 100.0f), barH }, 0.5f, 6, C(96, 216, 208));
            for (int i = 0; i < wantedStars; i++) DrawPoly(Vector2{ bx + barW - i * 22.0f * uiScale, by2 + 30.0f * uiScale }, 5, 8.0f * uiScale, -18.0f, C(250, 208, 65));
            if (aiming && !phoneOpen) DrawAimIcon(Vector2{ sw * 0.5f, sh * 0.48f }, 16.0f * uiScale, C(255, 255, 255, 220), true);
            DrawRingButton(joyC, joyR, C(20, 26, 36, 130), C(225, 236, 248, 190), 2.5f);
            Vector2 knob = joyC;
            if (touch.DownInCircle(joyC, joyR + 28.0f, &knob)) { float dx = knob.x - joyC.x, dy = knob.y - joyC.y, d = std::sqrt(dx * dx + dy * dy); if (d > joyR * 0.52f) { knob.x = joyC.x + dx * (joyR * 0.52f / d); knob.y = joyC.y + dy * (joyR * 0.52f / d); } }
            DrawCircleV(knob, joyR * 0.34f, C(235, 242, 250, 175));
            DrawRingButton(aimC, aimR, aiming ? C(180, 42, 42, 175) : C(20, 26, 36, 150), aiming ? C(255, 196, 196, 230) : C(228, 238, 250, 205), 2.8f);
            DrawAimIcon(aimC, aimR * 0.62f, WHITE, aiming);
            DrawRingButton(gunC, gunR, C(20, 26, 36, 155), C(228, 238, 250, 200), 2.4f);
            DrawGunIcon(gunC, gunR * 1.1f, weapon, WHITE);
            DrawSwapBadge(Vector2{ gunC.x + gunR * 0.68f, gunC.y - gunR * 0.68f }, 12.0f * uiScale, C(240, 200, 88));
            DrawRingButton(runC, runR, running ? C(46, 148, 108, 190) : C(20, 26, 36, 155), C(228, 238, 250, 200), 2.4f);
            DrawRunIcon(runC, runR * 1.05f, WHITE);
        } else if (mode == MODE_DRIVE) {
            Rectangle spdRect{ (float)sw * 0.5f - 62.0f * uiScale, 20.0f * uiScale, 124.0f * uiScale, 36.0f * uiScale };
            DrawPillBox(spdRect, 0.5f, C(16, 22, 32, 195), C(225, 236, 248, 180), 1.8f);
            const char* spdTxt = TextFormat("%d km/h", (int)(std::fabs(carSpeed) * 3.6f));
            DrawText(spdTxt, (int)(spdRect.x + (spdRect.width - MeasureText(spdTxt, (int)(18 * uiScale))) * 0.5f), (int)(spdRect.y + 9.0f * uiScale), (int)(18 * uiScale), WHITE);
            DrawRingButton(steerLC, steerR, touch.DownInCircle(steerLC, steerR + 10.0f) ? C(235, 240, 248, 165) : C(20, 26, 36, 145), C(230, 240, 250, 210), 2.6f);
            DrawRingButton(steerRC, steerR, touch.DownInCircle(steerRC, steerR + 10.0f) ? C(235, 240, 248, 165) : C(20, 26, 36, 145), C(230, 240, 250, 210), 2.6f);
            DrawLineEx(Vector2{ steerLC.x + 8 * uiScale, steerLC.y - 16 * uiScale }, Vector2{ steerLC.x - 10 * uiScale, steerLC.y }, 4.0f, WHITE);
            DrawLineEx(Vector2{ steerLC.x - 10 * uiScale, steerLC.y }, Vector2{ steerLC.x + 8 * uiScale, steerLC.y + 16 * uiScale }, 4.0f, WHITE);
            DrawLineEx(Vector2{ steerRC.x - 8 * uiScale, steerRC.y - 16 * uiScale }, Vector2{ steerRC.x + 10 * uiScale, steerRC.y }, 4.0f, WHITE);
            DrawLineEx(Vector2{ steerRC.x + 10 * uiScale, steerRC.y }, Vector2{ steerRC.x - 8 * uiScale, steerRC.y + 16 * uiScale }, 4.0f, WHITE);
            DrawPillBox(brakeRect, 0.22f, touch.DownInRect(brakeRect) ? C(220, 72, 72, 210) : C(36, 42, 52, 185), C(225, 232, 240, 210), 2.4f);
            for (int i = 0; i < 3; i++) DrawRectangle((int)(brakeRect.x + 14 * uiScale), (int)(brakeRect.y + (22 + i * 24) * uiScale), (int)(brakeRect.width - 28 * uiScale), (int)(6 * uiScale), C(210, 216, 224, 210));
            DrawPillBox(gasRect, 0.22f, touch.DownInRect(gasRect) ? C(72, 198, 122, 210) : C(36, 42, 52, 185), C(225, 232, 240, 210), 2.4f);
            for (int i = 0; i < 4; i++) DrawRectangle((int)(gasRect.x + 14 * uiScale), (int)(gasRect.y + (22 + i * 28) * uiScale), (int)(gasRect.width - 28 * uiScale), (int)(8 * uiScale), C(210, 216, 224, 210));
        } else {
            float lx = 54.0f * uiScale, rx = (float)sw - 54.0f * uiScale, lyTop = (float)sh * 0.28f, lyBot = (float)sh * 0.56f;
            DrawLineEx(Vector2{ lx, lyTop }, Vector2{ lx, lyBot }, 2.2f, C(235, 242, 250, 190));
            DrawLineEx(Vector2{ rx, lyTop }, Vector2{ rx, lyBot }, 2.2f, C(235, 242, 250, 190));
            for (int i = 0; i <= 4; i++) { float ty = LerpF(lyBot, lyTop, (float)i / 4.0f); DrawLineEx(Vector2{ lx - 8 * uiScale, ty }, Vector2{ lx + 8 * uiScale, ty }, 2.0f, C(235, 242, 250, 180)); DrawLineEx(Vector2{ rx - 8 * uiScale, ty }, Vector2{ rx + 8 * uiScale, ty }, 2.0f, C(235, 242, 250, 180)); }
            float ay = LerpF(lyBot, lyTop, ClampF(heliPos.y / 195.0f, 0.0f, 1.0f));
            DrawPillBox(Rectangle{ lx - 22 * uiScale, ay - 13 * uiScale, 54 * uiScale, 26 * uiScale }, 0.4f, C(16, 24, 34, 210), C(220, 235, 250, 190), 1.6f);
            DrawText(TextFormat("%d", (int)heliPos.y), (int)(lx - 10 * uiScale), (int)(ay - 7 * uiScale), (int)(15 * uiScale), WHITE);
            int kts = (int)(std::fabs(heliHorizSpeed) * 2.2f);
            float sy = LerpF(lyBot, lyTop, ClampF((float)kts / 120.0f, 0.0f, 1.0f));
            DrawPillBox(Rectangle{ rx - 32 * uiScale, sy - 13 * uiScale, 54 * uiScale, 26 * uiScale }, 0.4f, C(16, 24, 34, 210), C(220, 235, 250, 190), 1.6f);
            DrawText(TextFormat("%d", kts), (int)(rx - 18 * uiScale), (int)(sy - 7 * uiScale), (int)(15 * uiScale), WHITE);
            DrawRingButton(flyJoyLC, joyR, C(20, 26, 36, 130), C(225, 236, 248, 190), 2.5f); DrawCircleV(flyJoyLC, joyR * 0.34f, C(235, 242, 250, 170));
            DrawRingButton(flyJoyRC, joyR, C(20, 26, 36, 130), C(225, 236, 248, 190), 2.5f); DrawRing(flyJoyRC, joyR * 0.42f, joyR * 0.48f, 0.0f, 360.0f, 28, C(235, 242, 250, 190)); DrawCircleV(flyJoyRC, joyR * 0.16f, WHITE);
        }

        if (showDoorBtn && !phoneOpen) { DrawRingButton(doorC, doorR, C(18, 26, 38, 180), C(238, 244, 250, 215), 2.5f); DrawCarDoorIcon(doorC, doorR * 1.15f, WHITE); }

        if (phoneOpen && mode == MODE_WALK) {
            DrawRectangle(0, 0, sw, sh, C(8, 10, 16, 150));
            Rectangle pCard{ (float)sw * 0.5f - 150.0f, (float)sh * 0.5f - 195.0f, 300.0f, 390.0f };
            DrawPillBox(pCard, 0.10f, C(18, 24, 36, 245), C(220, 182, 74, 230), 3.0f);
            DrawText("SOLARIA OS", (int)(pCard.x + 86), (int)(pCard.y + 24), 22, C(240, 198, 86));
            DrawText(TextFormat("TIME: %02d:%02d", (int)hour, (int)((hour - (int)hour) * 60.0f)), (int)(pCard.x + 28), (int)(pCard.y + 74), 19, WHITE);
            DrawText(TextFormat("CASH: $%d", money), (int)(pCard.x + 28), (int)(pCard.y + 108), 19, C(110, 235, 145));
            DrawText(TextFormat("WEAPON: %s", (weapon == WEP_FIST) ? "FIST" : (weapon == WEP_9MM ? "9MM" : "AK47")), (int)(pCard.x + 28), (int)(pCard.y + 142), 19, C(220, 230, 245));
            DrawText(TextFormat("POS: %.0f, %.0f", playerPos.x, playerPos.z), (int)(pCard.x + 28), (int)(pCard.y + 176), 18, C(180, 196, 218));
            DrawText("WORLD: 100 km x 100 km", (int)(pCard.x + 28), (int)(pCard.y + 208), 17, C(155, 175, 200));
            Rectangle rstR{ (float)sw * 0.5f - 110.0f, (float)sh * 0.5f + 78.0f, 220.0f, 44.0f }, closeR{ (float)sw * 0.5f - 110.0f, (float)sh * 0.5f + 132.0f, 220.0f, 44.0f };
            DrawPillBox(rstR, 0.25f, C(36, 118, 72), WHITE, 1.5f); DrawText("RESET POSITION", (int)(rstR.x + 28), (int)(rstR.y + 13), 18, WHITE);
            DrawPillBox(closeR, 0.25f, C(148, 46, 52), WHITE, 1.5f); DrawText("CLOSE", (int)(closeR.x + 78), (int)(closeR.y + 13), 18, WHITE);
        }
        EndDrawing();
    }

    UnloadModel(roadMod); UnloadModel(sandMod); UnloadModel(oceanMod); UnloadModel(bldgMod1); UnloadModel(bldgMod2);
    UnloadTexture(texRoad); UnloadTexture(texSand); UnloadTexture(texOcean);
    UnloadTexture(texBldgD1); UnloadTexture(texBldgD2); UnloadTexture(texBldgN1); UnloadTexture(texBldgN2);
    CloseWindow();
    return 0;
}
