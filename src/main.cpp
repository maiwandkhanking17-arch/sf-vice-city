#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <limits>

// ============================================================
//   THE M.Kz STUDIO — SAN FRANCISCO VICE CITY (PURE C++17)
//   Open-World Engine: Physics, 7 Regions, NPCs, Police, Phone
// ============================================================

struct VehicleSpec {
    int code;
    std::string name;
    std::string category;
    int maxKmh;
    double accel;
    double fuelRate;
    bool armed;
};

struct Region {
    int id;
    std::string name;
    std::string biome;
    std::string landmark;
    std::string roadChar;
    std::string leftChar;
    std::string rightChar;
    int baseDanger;
};

struct TrafficCar {
    double x;
    double z;
    double speed;
    int dir;          // +1 south, -1 north
    char glyph;       // 'V' sedan, 'S' SUV, 'T' truck, 'P' police
    bool chasing;
};

struct Pedestrian {
    double x;
    double z;
    double speed;
    int dir;
};

struct Weapon {
    int id;
    std::string name;
    int damage;
    int ammo;
    int maxAmmo;
    bool owned;
};

static const std::vector<Region> REGIONS = {
    {0, "SF Vice City Metro",        "Urban Coast",   "Downtown Towers & Grand Mosque",  " ", "\033[40m#\033[0m", "\033[36m~\033[0m", 1},
    {1, "Vice Beach & Island",       "Tropical",      "Anchor Pier, Yachts & Palm Strip", " ", "\033[33m.\033[0m", "\033[1;36m~\033[0m", 0},
    {2, "Alpine Canyon & Dam",       "Mountain",      "Red Suspension Bridge & Giant Dam"," ", "\033[37m^\033[0m", "\033[34m=\033[0m", 1},
    {3, "Krestonia Outlaw Badlands", "Outlaw Zone",   "Crimson Syndicate Ruins & Arena",  " ", "\033[31m!\033[0m", "\033[33m/\033[0m", 4},
    {4, "Desert Airport Hub",        "Arid Plateau",  "4km Runway & Volcano Ridge",       " ", "\033[33m:\033[0m", "\033[31m^\033[0m", 2},
    {5, "Luxury Bungalow Peninsula", "Coastal Villa", "2-Story Villas, Pools & Gardens",  " ", "\033[32mH\033[0m", "\033[36m~\033[0m", 0},
    {6, "Fortified Military Sector", "Restricted",    "Radar Base, Barracks & Tank Yard", " ", "\033[32m#\033[0m", "\033[37mX\033[0m", 5}
};

static const std::vector<std::string> CAMERAS = {
    "Chase", "Close", "Hood", "Side", "Drone"
};

static const std::vector<std::string> COLORS = {
    "Gold", "ViperRed", "OceanBlue", "Emerald", "Cyan",
    "MatteBlack", "PearlWhite", "SunsetOrange", "RoyalPurple"
};

static const std::vector<std::string> RADIO_STATIONS = {
    "OFF",
    "Vice Synth FM",
    "SF Midnight Jazz",
    "Krestonia Rock",
    "Coastline Lo-Fi",
    "Velocity Electro"
};

static const std::vector<std::string> WEATHERS = {
    "Clear Sky",
    "Partly Cloudy",
    "Golden Haze",
    "Coastal Fog",
    "Light Rain",
    "Thunderstorm",
    "Windy Gusts",
    "Night Dew"
};

static const std::vector<VehicleSpec> VEHICLES = {
    {1000, "Starter Sedan",          "Car",       180, 18.0, 0.55, false},
    {1002, "Bugatti Hyper GT",       "Hypercar",  425, 38.0, 1.05, false},
    {1008, "McLaren Apex S",         "Hypercar",  395, 36.0, 0.95, false},
    {1010, "Dodge Viper Coupe",      "Muscle",    335, 31.0, 0.90, false},
    {1015, "Viper Red GT",           "Muscle",    345, 32.0, 0.92, false},
    {1020, "Mustang Fastback",       "Muscle",    295, 27.0, 0.80, false},
    {1025, "Land Cruiser 4x4",       "SUV",       215, 20.0, 0.85, false},
    {1030, "G-Wagon Luxury",         "SUV",       225, 22.0, 0.95, false},
    {1045, "Hayabusa Superbike",     "Bike",      315, 40.0, 0.40, false},
    {1050, "Land Cruiser Desert",    "SUV",       220, 21.0, 0.85, false},
    {1055, "City Scooter",           "Scooter",    85, 11.0, 0.18, false},
    {1065, "Mountain Bicycle",       "Bike",       38,  7.0, 0.00, false},
    {1075, "Vice City Taxi",         "Service",   190, 19.0, 0.65, false},
    {1088, "Police Interceptor",     "Police",    275, 28.0, 0.82, false},
    {1090, "Police Patrol AWD",      "Police",    255, 25.0, 0.78, false},
    {1092, "SWAT Armored Van",       "Police",    165, 16.0, 1.10, false},
    {1095, "City Ambulance",         "Emergency", 185, 18.0, 0.75, false},
    {1098, "Fire Rescue Engine",     "Emergency", 155, 15.0, 1.25, false},
    {1120, "Metro City Bus",         "Transit",   125, 11.0, 1.20, false},
    {1135, "Heavy Delivery Truck",   "Truck",     135, 12.0, 1.10, false},
    {1140, "Articulated Lorry",      "Truck",     120, 10.0, 1.40, false},
    {1155, "Farm Tractor",           "Utility",    55,  8.0, 0.60, false},
    {1405, "F1 Halo Racer",          "Race",      380, 44.0, 1.15, false},
    {1500, "Bullet Express Train",   "Rail",      320, 26.0, 0.90, false},
    {1520, "Harbor Speedboat",       "Marine",    145, 22.0, 0.85, false},
    {1525, "Luxury Vice Yacht",      "Marine",     95, 14.0, 1.10, false},
    {1550, "Stunt Prop Plane",       "Air",       290, 30.0, 0.95, false},
    {1560, "Executive Private Jet",  "Air",       890, 52.0, 1.65, false},
    {1570, "Combat Helicopter",      "Air",       315, 34.0, 1.25, true},
    {1650, "Military 120mm Tank",    "Military",   88, 12.0, 1.60, true},
    {1850, "Orbital Boost Rocket",   "Special",  1600, 90.0, 2.50, false},
    {1922, "Classified UFO",         "Special",  2200, 99.0, 0.00, true}
};

struct GameState {
    // Clock & auto environment
    double dayHours = 16.5;       // Starts at 16:30 golden afternoon
    double weatherTimer = 0.0;
    int weatherIndex = 2;         // Golden Haze

    // Player & Vehicle
    std::string playerName = "Solaria";
    int regionId = 0;
    bool inCar = false;
    int camIndex = 0;
    int radioIndex = 0;

    int carCode = 1002;
    std::string carName = "Bugatti Hyper GT";
    std::string carCategory = "Hypercar";
    std::string carColor = "Gold";
    int maxKmh = 425;
    double accel = 38.0;
    double fuelRate = 1.05;
    bool carArmed = false;
    int engineLevel = 1;          // 1..5
    double tireHealth = 100.0;
    double carHealth = 100.0;

    // World coordinates (X: -22..+32, Z: -240..+240)
    double px = 13.5, pz = 18.0;
    double cx = 6.5,  cz = 14.0;
    double speedKmh = 0.0;
    double steering = 0.0;
    double fuel = 100.0;
    double nitro = 100.0;

    // Stats & Economy
    int hp = 100;
    int armor = 50;
    int cash = 5000;
    int bank = 3000;
    int stars = 0;
    double starCooldown = 0.0;
    int activeWeapon = 0;
    int vehiclesSpawned = 1;
    int collisions = 0;
    double distanceKm = 0.0;

    std::vector<Weapon> weapons = {
        {0, "Unarmed",      10,  0,   0, true},
        {1, "9mm Pistol",   25, 48, 120, true},
        {2, "AK-47 Rifle",  42, 60, 240, false},
        {3, "RPG-7 Launcher",95, 6,  20, false},
        {4, "Tank 120mm",  150, 12,  40, false}
    };

    std::vector<TrafficCar> traffic = {
        { 2.8, -28.0, 14.0, -1, 'V', false},
        {-3.4,  24.0, 11.0,  1, 'S', false},
        { 8.2,  70.0, 10.0, -1, 'T', false},
        {-8.2, -62.0, 18.0,  1, 'P', false},
        { 3.0, -120.0, 16.0,-1, 'V', false}
    };

    std::vector<Pedestrian> peds = {
        { 14.2,  -6.0, 2.2,  1},
        {-13.0,  12.0, 2.0, -1},
        { 15.0,  42.0, 2.4, -1},
        {-13.2, -48.0, 1.9,  1}
    };
};

// -------------------- UTILITIES --------------------
void clearScreen() { std::cout << "\033[2J\033[H"; }

int readIntSafe(int fallback = -1) {
    int val;
    if (std::cin >> val) return val;
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return fallback;
}

std::string formatClock(double hours) {
    while (hours >= 24.0) hours -= 24.0;
    while (hours < 0.0)   hours += 24.0;
    int h = static_cast<int>(hours);
    int m = static_cast<int>((hours - h) * 60.0);
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << h << ":"
        << std::setw(2) << std::setfill('0') << m;
    return oss.str();
}

std::string skyPhase(double h) {
    if (h >= 5.0 && h < 7.5)   return "Dawn";
    if (h >= 7.5 && h < 16.8)  return "Daylight";
    if (h >= 16.8 && h < 19.2) return "Golden Sunset";
    if (h >= 19.2 && h < 21.0) return "Dusk";
    return "Night";
}

int currentGear(double kmh, bool inCar) {
    if (!inCar || std::abs(kmh) < 1.0) return 0;
    if (kmh < 0) return -1;
    if (kmh < 45)  return 1;
    if (kmh < 95)  return 2;
    if (kmh < 155) return 3;
    if (kmh < 225) return 4;
    if (kmh < 310) return 5;
    return 6;
}

std::string gearLabel(double kmh, bool inCar) {
    int g = currentGear(kmh, inCar);
    if (g == -1) return "R";
    if (g == 0)  return "N";
    return std::to_string(g);
}

int currentRpm(double kmh, bool inCar) {
    if (!inCar) return 0;
    double absSpd = std::abs(kmh);
    if (absSpd < 1.0) return 850;
    double ratio = std::fmod(absSpd, 55.0) / 55.0;
    return std::min(9000, 1500 + static_cast<int>(ratio * 6500));
}

const VehicleSpec* findVehicle(int code) {
    for (const auto& v : VEHICLES) {
        if (v.code == code) return &v;
    }
    return nullptr;
}

void applyVehicle(GameState& g, const VehicleSpec& v, bool resetPos) {
    g.carCode = v.code;
    g.carName = v.name;
    g.carCategory = v.category;
    g.maxKmh = static_cast<int>(v.maxKmh * (1.0 + (g.engineLevel - 1) * 0.06));
    g.accel = v.accel * (1.0 + (g.engineLevel - 1) * 0.08);
    g.fuelRate = v.fuelRate;
    g.carArmed = v.armed;
    g.fuel = 100.0;
    g.carHealth = 100.0;
    g.tireHealth = 100.0;
    g.speedKmh = 0.0;
    g.vehiclesSpawned++;
    if (v.code == 1650) g.weapons[4].owned = true;
    if (resetPos) {
        g.cx = std::max(-10.0, std::min(10.0, g.px - 4.0));
        g.cz = g.pz;
    }
}

// -------------------- UNSKIPPABLE INTRO --------------------
void showSplash() {
    clearScreen();
    std::cout << "\033[1;33m==============================================\033[0m\n";
    std::cout << "\033[1;37m                THE M.Kz STUDIO               \033[0m\n";
    std::cout << "\033[1;36m         SAN FRANCISCO VICE CITY (C++17)      \033[0m\n";
    std::cout << "\033[1;33m==============================================\033[0m\n\n";
    const int steps = 20;
    for (int i = 0; i <= steps; ++i) {
        int pct = i * 5;
        std::cout << "\r\033[1;33m[\033[0m";
        for (int b = 0; b < steps; ++b)
            std::cout << (b < i ? "\033[1;32m#\033[0m" : "-");
        std::cout << "\033[1;33m]\033[0m " << std::setw(3) << pct << "% "
                  << (pct < 25 ? "Booting C++17 Engine...   " :
                      pct < 55 ? "Loading 7 Megaregions...  " :
                      pct < 82 ? "Spawning Cast & Traffic..." :
                      pct < 98 ? "Syncing 24h Sky Clock...  " :
                                 "Entering SF Vice City!    ")
                  << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(250)); // 5s unskippable
    }
    std::cout << "\n";
}

// -------------------- SAVE / LOAD --------------------
void saveGame(const GameState& g) {
    std::ofstream out("savegame.txt");
    if (!out) return;
    out << g.dayHours << " " << g.weatherIndex << " " << g.regionId << " "
        << g.carCode << " " << g.carColor << " " << g.engineLevel << " "
        << g.px << " " << g.pz << " " << g.cx << " " << g.cz << " "
        << g.fuel << " " << g.nitro << " " << g.carHealth << " " << g.tireHealth << " "
        << g.hp << " " << g.armor << " " << g.cash << " " << g.bank << " "
        << g.stars << " " << g.radioIndex << " " << g.vehiclesSpawned << " "
        << g.collisions << " " << g.distanceKm << "\n";
    for (const auto& w : g.weapons) {
        out << (w.owned ? 1 : 0) << " " << w.ammo << " ";
    }
    out << "\n";
}

void loadGame(GameState& g) {
    std::ifstream in("savegame.txt");
    if (!in) return;
    in >> g.dayHours >> g.weatherIndex >> g.regionId
       >> g.carCode >> g.carColor >> g.engineLevel
       >> g.px >> g.pz >> g.cx >> g.cz
       >> g.fuel >> g.nitro >> g.carHealth >> g.tireHealth
       >> g.hp >> g.armor >> g.cash >> g.bank
       >> g.stars >> g.radioIndex >> g.vehiclesSpawned
       >> g.collisions >> g.distanceKm;
    for (auto& w : g.weapons) {
        int own = 0;
        if (in >> own >> w.ammo) w.owned = (own == 1);
    }
    if (const auto* spec = findVehicle(g.carCode)) {
        g.carName = spec->name;
        g.carCategory = spec->category;
        g.maxKmh = static_cast<int>(spec->maxKmh * (1.0 + (g.engineLevel - 1) * 0.06));
        g.accel = spec->accel * (1.0 + (g.engineLevel - 1) * 0.08);
        g.fuelRate = spec->fuelRate;
        g.carArmed = spec->armed;
    }
}

// -------------------- SIMULATION --------------------
void updateEnvironment(GameState& g, double dt) {
    // Slow real-life pacing: 30 real minutes = 24 in-game hours
    g.dayHours = std::fmod(g.dayHours + (dt * 24.0 / 1800.0), 24.0);
    g.weatherTimer += dt;
    if (g.weatherTimer > 120.0) { // Weather shifts automatically every 2 min
        g.weatherTimer = 0.0;
        g.weatherIndex = (g.weatherIndex + 1 + (std::rand() % 2)) % static_cast<int>(WEATHERS.size());
    }
    if (g.stars > 0) {
        g.starCooldown += dt;
        if (g.starCooldown > 55.0) {
            g.starCooldown = 0.0;
            g.stars = std::max(0, g.stars - 1);
        }
    }
    g.nitro = std::min(100.0, g.nitro + dt * 2.5);
}

std::string updateActorsAndCollisions(GameState& g, double dt) {
    std::string eventMsg;
    for (auto& p : g.peds) {
        p.z += p.dir * p.speed * dt;
        if (p.z > 220.0) p.z = -220.0;
        if (p.z < -220.0) p.z = 220.0;
    }
    for (auto& t : g.traffic) {
        if (t.glyph == 'P' && g.stars > 0) {
            t.chasing = true;
            double targetX = g.inCar ? g.cx : g.px;
            double targetZ = g.inCar ? g.cz : g.pz;
            t.x += (targetX > t.x ? 1.0 : -1.0) * std::min(std::abs(targetX - t.x), 3.0 * dt);
            t.z += (targetZ > t.z ? 1.0 : -1.0) * std::min(std::abs(targetZ - t.z), (14.0 + g.stars * 2.5) * dt);
        } else {
            t.chasing = false;
            t.z += t.dir * t.speed * dt;
            if (t.z > 230.0) t.z = -230.0;
            if (t.z < -230.0) t.z = 230.0;
        }

        if (g.inCar && std::abs(g.cx - t.x) < 2.2 && std::abs(g.cz - t.z) < 4.0) {
            g.collisions++;
            g.speedKmh *= 0.45;
            g.carHealth = std::max(10.0, g.carHealth - 8.0);
            g.tireHealth = std::max(15.0, g.tireHealth - 4.0);
            t.z += (t.z >= g.cz ? 7.0 : -7.0);
            if (t.glyph == 'P') {
                g.stars = std::min(5, g.stars + 1);
                g.starCooldown = 0.0;
                eventMsg = "HIT POLICE CRUISER! Wanted level raised to " + std::to_string(g.stars) + "*";
            } else {
                eventMsg = "CRASH! Traffic collision (-8% body integrity).";
            }
        }
    }
    return eventMsg;
}

// -------------------- LIVE ANSI WORLD VIEW --------------------
void drawWorldView(const GameState& g) {
    const Region& r = REGIONS[g.regionId];
    const int W = 40;
    const int H = 13;
    double focusZ = g.inCar ? g.cz : g.pz;
    double zSpan = (g.camIndex == 4) ? 90.0 :
                   (g.camIndex == 1) ? 26.0 :
                   (g.camIndex == 2) ? 32.0 : 48.0;

    std::cout << "\033[1;34m+----------------------------------------+\033[0m\n";
    for (int row = 0; row < H; ++row) {
        double wz = focusZ - zSpan / 2.0 + (row / static_cast<double>(H - 1)) * zSpan;
        std::cout << "\033[1;34m|\033[0m";
        for (int col = 0; col < W; ++col) {
            double wx = -22.0 + (col / static_cast<double>(W - 1)) * 54.0;
            std::string ch = r.roadChar;

            if (wx < -14.0) ch = r.leftChar;
            else if (wx < -12.0) ch = "\033[37m.\033[0m";
            else if (wx > -0.6 && wx < 0.6) ch = "\033[33m|\033[0m";
            else if (wx >= -12.0 && wx <= 12.0) {
                ch = (std::fmod(std::abs(wz), 10.0) < 1.8 && (std::abs(wx - 6.0) < 0.6 || std::abs(wx + 6.0) < 0.6))
                     ? "\033[90m:\033[0m" : " ";
            } else if (wx < 17.0) ch = "\033[32m.\033[0m";
            else if (wx < 24.0) ch = "\033[33m~\033[0m";
            else ch = r.rightChar;

            // Palms / Lamp posts along road edge
            if ((std::abs(wx - 16.0) < 0.9 || std::abs(wx + 13.0) < 0.9) &&
                std::fmod(std::abs(wz), 20.0) < 2.2) {
                ch = "\033[1;32m*\033[0m";
            }

            // Zain's Garage (15.2, 10.5) & Maya (12.2, 9.6) in Metro, Devil in Krestonia
            if (g.regionId == 0) {
                if (std::abs(wx - 15.2) < 1.0 && std::abs(wz - 10.5) < 2.2) ch = "\033[1;36mZ\033[0m";
                if (std::abs(wx - 12.2) < 1.0 && std::abs(wz - 9.6) < 2.2)  ch = "\033[1;32mM\033[0m";
            } else if (g.regionId == 3) {
                if (std::abs(wx - 0.0) < 1.4 && std::abs(wz + 30.0) < 2.6)  ch = "\033[1;31mD\033[0m";
            }

            // Pedestrians
            for (const auto& p : g.peds) {
                if (std::abs(wx - p.x) < 0.9 && std::abs(wz - p.z) < 2.0) ch = "\033[37mp\033[0m";
            }

            // Traffic & Police
            for (const auto& t : g.traffic) {
                if (std::abs(wx - t.x) < 1.0 && std::abs(wz - t.z) < 2.6) {
                    if (t.glyph == 'P') ch = "\033[1;34mP\033[0m";
                    else if (t.glyph == 'T') ch = "\033[33mT\033[0m";
                    else if (t.glyph == 'S') ch = "\033[35mS\033[0m";
                    else ch = "\033[1;31mV\033[0m";
                }
            }

            // Player Car & Solaria
            if (std::abs(wx - g.cx) < 1.1 && std::abs(wz - g.cz) < 2.8)
                ch = "\033[1;33mC\033[0m";
            if (!g.inCar && std::abs(wx - g.px) < 1.0 && std::abs(wz - g.pz) < 2.4)
                ch = "\033[1;37m@\033[0m";

            std::cout << ch;
        }
        std::cout << "\033[1;34m|\033[0m\n";
    }
    std::cout << "\033[1;34m+----------------------------------------+\033[0m\n";
    std::cout << " @=Solaria C=Car Z=Zain M=Maya D=Devil P=Police V/S/T=Traffic\n";
}

void drawHUD(const GameState& g, const std::string& msg) {
    clearScreen();
    const Region& r = REGIONS[g.regionId];
    std::string starStr;
    for (int i = 0; i < 5; ++i) starStr += (i < g.stars ? "*" : "-");

    std::cout << "\033[1;33mTHE M.Kz · SF VICE CITY [PURE C++17]\033[0m  |  "
              << formatClock(g.dayHours) << " (" << skyPhase(g.dayHours) << ", "
              << WEATHERS[g.weatherIndex] << ")\n";
    std::cout << "Zone: \033[1;36m" << r.name << "\033[0m  |  Cam: " << CAMERAS[g.camIndex]
              << "  |  Wanted: \033[1;31m[" << starStr << "]\033[0m\n";
    std::cout << "Mode: " << (g.inCar ? "\033[1;32mDRIVING\033[0m" : "\033[1;37mON FOOT\033[0m")
              << "  |  HP:" << g.hp << " AR:" << g.armor
              << "  |  $" << g.cash << " (Bank $" << g.bank << ")"
              << "  |  Radio: " << RADIO_STATIONS[g.radioIndex] << "\n";
    std::cout << "Car : " << g.carName << " [" << g.carColor << " Lv" << g.engineLevel << "]  |  "
              << static_cast<int>(g.speedKmh) << " KM/H  G:" << gearLabel(g.speedKmh, g.inCar)
              << "  " << currentRpm(g.speedKmh, g.inCar) << " RPM"
              << "  Fuel:" << static_cast<int>(g.fuel) << "%  N2O:" << static_cast<int>(g.nitro) << "%\n";

    drawWorldView(g);
    if (!msg.empty()) std::cout << "\033[1;33m> " << msg << "\033[0m\n";
    std::cout << "[W]Gas/Fwd [S]Brake/Rev [A/D]Steer [N]N2O/Sprint [E]Car [C]Cam\n";
    std::cout << "[P]Phone(Foot) [Z]ZainGarage [M]Maya [F]Fire [G]Gun [Q]Save&Quit > ";
}

// -------------------- PHONE (ON FOOT ONLY) --------------------
std::string openPhone(GameState& g) {
    if (g.inCar) {
        return "PHONE LOCKED: Exit your vehicle [E] to use Solaria Phone.";
    }
    while (true) {
        clearScreen();
        std::cout << "\033[1;36m+------------------------------+\033[0m\n";
        std::cout << "\033[1;36m|  SOLARIA OS   " << formatClock(g.dayHours) << "   5G 92%  |\033[0m\n";
        std::cout << "\033[1;36m+------------------------------+\033[0m\n";
        std::cout << "  1. Vehicle Dialer (1000-1922)\n";
        std::cout << "  2. Garage Paint (Current: " << g.carColor << ")\n";
        std::cout << "  3. Radio Stations (" << RADIO_STATIONS[g.radioIndex] << ")\n";
        std::cout << "  4. Bank & ATM (Cash $" << g.cash << " / Bank $" << g.bank << ")\n";
        std::cout << "  5. Region Map & Fast Travel\n";
        std::cout << "  6. Player Stats & Utility Codes\n";
        std::cout << "  0. Close Phone\n";
        std::cout << "App > ";
        int choice = readIntSafe(0);
        if (choice == 0) return "Closed phone.";

        if (choice == 1) {
            std::cout << "\n--- VEHICLE CODES (Sample) ---\n";
            for (const auto& v : VEHICLES) {
                std::cout << " " << v.code << ": " << std::left << std::setw(22) << v.name
                          << " (" << v.maxKmh << " KM/H)\n";
            }
            std::cout << "Utility: 9111=ClearStars 9222=Heal 9333=Refuel 9444=Guns 9555=+$5k 9999=Reset\n";
            std::cout << "Dial > ";
            int code = readIntSafe(-1);
            if (code == 9111) { g.stars = 0; return "Wanted stars cleared (9111)."; }
            if (code == 9222) { g.hp = 100; g.armor = 100; return "HP & Armor restored (9222)."; }
            if (code == 9333) { g.fuel = 100.0; g.nitro = 100.0; return "Fuel & N2O refilled (9333)."; }
            if (code == 9444) {
                for (auto& w : g.weapons) { w.owned = true; w.ammo = w.maxAmmo; }
                return "All weapons unlocked & loaded (9444).";
            }
            if (code == 9555) { g.cash += 5000; return "+$5,000 bonus wired (9555)."; }
            if (code == 9999) {
                g.px = 13.5; g.pz = 18.0; g.cx = 6.5; g.cz = 14.0;
                g.fuel = 100.0; g.speedKmh = 0;
                return "Reset to SF Vice Blvd & refueled (9999).";
            }
            if (const auto* spec = findVehicle(code)) {
                applyVehicle(g, *spec, true);
                return "Spawned " + spec->name + " [" + std::to_string(code) + "] next to you!";
            }
            return "Invalid code. Try 1002, 1015, 1050, 1088, 1405, 1650, 1922.";
        } else if (choice == 2) {
            std::cout << "\nColors:\n";
            for (size_t i = 0; i < COLORS.size(); ++i)
                std::cout << "  " << (i + 1) << ". " << COLORS[i] << "\n";
            std::cout << "Select > ";
            int ci = readIntSafe(0);
            if (ci >= 1 && ci <= static_cast<int>(COLORS.size())) {
                g.carColor = COLORS[ci - 1];
                return "Repainted " + g.carName + " to " + g.carColor + "!";
            }
        } else if (choice == 3) {
            std::cout << "\nStations:\n";
            for (size_t i = 0; i < RADIO_STATIONS.size(); ++i)
                std::cout << "  " << i << ". " << RADIO_STATIONS[i] << "\n";
            std::cout << "Tune > ";
            int ri = readIntSafe(0);
            if (ri >= 0 && ri < static_cast<int>(RADIO_STATIONS.size())) {
                g.radioIndex = ri;
                return "Radio tuned to " + RADIO_STATIONS[ri];
            }
        } else if (choice == 4) {
            std::cout << "\n1. Deposit $1,000   2. Withdraw $1,000   0. Back\n> ";
            int bc = readIntSafe(0);
            if (bc == 1 && g.cash >= 1000) { g.cash -= 1000; g.bank += 1000; return "Deposited $1,000."; }
            if (bc == 2 && g.bank >= 1000) { g.bank -= 1000; g.cash += 1000; return "Withdrew $1,000."; }
        } else if (choice == 5) {
            std::cout << "\n--- 7 MEGAREGIONS ---\n";
            for (const auto& r : REGIONS)
                std::cout << "  " << (r.id + 1) << ". " << r.name << " (" << r.landmark << ")\n";
            std::cout << "Travel to # > ";
            int rid = readIntSafe(0);
            if (rid >= 1 && rid <= static_cast<int>(REGIONS.size())) {
                g.regionId = rid - 1;
                g.px = 13.5; g.pz = 18.0; g.cx = 6.5; g.cz = 14.0; g.speedKmh = 0;
                return "Fast traveled to " + REGIONS[g.regionId].name + "!";
            }
        } else if (choice == 6) {
            std::cout << "\nPlayer      : " << g.playerName << "\n";
            std::cout << "Distance    : " << std::fixed << std::setprecision(2) << g.distanceKm << " km\n";
            std::cout << "Spawned     : " << g.vehiclesSpawned << " vehicles\n";
            std::cout << "Collisions  : " << g.collisions << "\n";
            std::cout << "Car Health  : " << static_cast<int>(g.carHealth) << "% | Tires: "
                      << static_cast<int>(g.tireHealth) << "%\n";
            std::cout << "Weather     : " << WEATHERS[g.weatherIndex] << " (" << skyPhase(g.dayHours) << ")\n";
            std::cout << "Enter 0 to return > ";
            readIntSafe(0);
        }
    }
}

// -------------------- ZAIN'S DRIVE-IN GARAGE --------------------
std::string visitZainGarage(GameState& g) {
    clearScreen();
    std::cout << "\033[1;36m=== ZAIN'S DRIVE-IN GARAGE ===\033[0m\n";
    std::cout << "Zain: \"Welcome back, Solaria! Let's keep your ride sharp.\"\n";
    std::cout << "Cash: $" << g.cash << " | Engine Lv" << g.engineLevel
              << " | Body: " << static_cast<int>(g.carHealth)
              << "% | Fuel: " << static_cast<int>(g.fuel) << "%\n\n";
    std::cout << "  1. Full Repair & Tires ($300)\n";
    std::cout << "  2. Refuel & Nitro ($150)\n";
    std::cout << "  3. Engine Upgrade Lv" << (g.engineLevel + 1) << " ($1,500)\n";
    std::cout << "  0. Leave Garage\n> ";
    int ch = readIntSafe(0);
    if (ch == 1 && g.cash >= 300) {
        g.cash -= 300; g.carHealth = 100.0; g.tireHealth = 100.0;
        return "Zain repaired body & replaced all 4 tires.";
    } else if (ch == 2 && g.cash >= 150) {
        g.cash -= 150; g.fuel = 100.0; g.nitro = 100.0;
        return "Zain topped off fuel & N2O tank.";
    } else if (ch == 3 && g.engineLevel < 5 && g.cash >= 1500) {
        g.cash -= 1500; g.engineLevel++;
        if (const auto* spec = findVehicle(g.carCode)) {
            g.maxKmh = static_cast<int>(spec->maxKmh * (1.0 + (g.engineLevel - 1) * 0.06));
            g.accel = spec->accel * (1.0 + (g.engineLevel - 1) * 0.08);
        }
        return "Engine upgraded to Level " + std::to_string(g.engineLevel) + "!";
    }
    return "Left Zain's Garage.";
}

// -------------------- MAIN LOOP --------------------
int main() {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    GameState g;
    loadGame(g);
    showSplash(); // Unskippable THE M.Kz STUDIO splash

    auto last = std::chrono::steady_clock::now();
    std::string msg = "Pure C++17 ready. Walk to C and press [E] to drive, or [P] on foot for Phone.";
    char cmd;

    while (true) {
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        updateEnvironment(g, std::min(dt, 4.0));
        std::string ev = updateActorsAndCollisions(g, std::min(dt, 1.5));
        if (!ev.empty()) msg = ev;

        drawHUD(g, msg);
        if (!(std::cin >> cmd)) break;
        cmd = static_cast<char>(std::tolower(cmd));

        if (cmd == 'q') {
            saveGame(g);
            std::cout << "\nProgress saved to savegame.txt. See you in SF Vice City!\n";
            break;
        } else if (cmd == 'c') {
            g.camIndex = (g.camIndex + 1) % static_cast<int>(CAMERAS.size());
            msg = "Camera switched -> " + CAMERAS[g.camIndex];
        } else if (cmd == 'e') {
            if (!g.inCar) {
                double dist = std::hypot(g.px - g.cx, g.pz - g.cz);
                if (dist > 14.0) {
                    msg = "Move closer to your car (C) before entering.";
                } else {
                    g.inCar = true; g.speedKmh = 0.0;
                    msg = "Entered " + g.carName + ". Phone LOCKED while driving.";
                }
            } else {
                g.inCar = false; g.speedKmh = 0.0; g.steering = 0.0;
                g.px = std::min(16.0, g.cx + 3.0); g.pz = g.cz;
                msg = "Exited vehicle. On foot — Phone unlocked.";
            }
        } else if (cmd == 'p') {
            msg = openPhone(g);
        } else if (cmd == 'z') {
            msg = visitZainGarage(g);
        } else if (cmd == 'm') {
            if (g.stars > 0) msg = "Maya: \"Lay low or dial 9111 on foot to clear Police heat!\"";
            else if (g.regionId == 3) msg = "Maya: \"Careful—Devil's Crimson Syndicate controls Krestonia.\"";
            else msg = "Maya: \"Use [Z] for Zain's Garage or [P] on foot to warp across all 7 zones.\"";
        } else if (cmd == 'g') {
            int next = g.activeWeapon;
            for (int i = 1; i <= static_cast<int>(g.weapons.size()); ++i) {
                int idx = (g.activeWeapon + i) % static_cast<int>(g.weapons.size());
                if (g.weapons[idx].owned) { next = idx; break; }
            }
            g.activeWeapon = next;
            msg = "Equipped: " + g.weapons[g.activeWeapon].name +
                  " (Ammo: " + std::to_string(g.weapons[g.activeWeapon].ammo) + ")";
        } else if (cmd == 'f') {
            Weapon& w = g.weapons[g.activeWeapon];
            if (w.id == 0) {
                msg = "Solaria threw a punch! Press [G] to switch weapon.";
            } else if (w.ammo <= 0) {
                msg = w.name + " empty! Dial 9444 on foot to reload.";
            } else {
                w.ammo--;
                g.stars = std::min(5, g.stars + 1);
                g.starCooldown = 0.0;
                msg = "FIRED " + w.name + " (" + std::to_string(w.damage) + " dmg, "
                    + std::to_string(w.ammo) + " left) -> Wanted " + std::to_string(g.stars) + "*";
            }
        } else if (cmd == 'w') {
            if (!g.inCar) {
                g.pz = std::max(-230.0, g.pz - 5.5);
                g.distanceKm += 0.005;
                msg = "Solaria walked forward.";
            } else if (g.fuel > 0.0 || g.fuelRate == 0.0) {
                double grip = 0.65 + 0.35 * (g.tireHealth / 100.0);
                g.speedKmh = std::min<double>(g.maxKmh, g.speedKmh + g.accel * grip);
                double step = g.speedKmh * 0.12;
                g.cz = std::max(-230.0, g.cz - step);
                g.distanceKm += step * 0.001;
                g.fuel = std::max(0.0, g.fuel - g.fuelRate);
                g.tireHealth = std::max(10.0, g.tireHealth - 0.12);
                msg = "Throttle ON: " + std::to_string(static_cast<int>(g.speedKmh))
                    + " KM/H (Gear " + gearLabel(g.speedKmh, true) + ")";
            } else {
                msg = "Out of fuel! Exit [E] and dial 9333 or visit Zain [Z].";
            }
        } else if (cmd == 'n') {
            if (!g.inCar) {
                g.pz = std::max(-230.0, g.pz - 11.5);
                g.distanceKm += 0.011;
                msg = "Solaria sprinted!";
            } else if (g.nitro >= 12.0 && (g.fuel > 1.5 || g.fuelRate == 0.0)) {
                g.nitro -= 12.0;
                g.speedKmh = std::min<double>(g.maxKmh * 1.25, g.speedKmh + g.accel * 1.7);
                double step = g.speedKmh * 0.16;
                g.cz = std::max(-230.0, g.cz - step);
                g.distanceKm += step * 0.001;
                g.fuel = std::max(0.0, g.fuel - g.fuelRate * 1.8);
                msg = "N2O BOOST! " + std::to_string(static_cast<int>(g.speedKmh)) + " KM/H";
            } else {
                msg = "Nitro recharging or low fuel.";
            }
        } else if (cmd == 's') {
            if (!g.inCar) {
                g.pz = std::min(230.0, g.pz + 4.5);
                msg = "Solaria stepped back.";
            } else {
                g.speedKmh = std::max(-38.0, g.speedKmh - 48.0);
                if (g.speedKmh < 0) {
                    g.cz = std::min(230.0, g.cz + std::abs(g.speedKmh) * 0.10);
                    msg = "Reversing: " + std::to_string(static_cast<int>(g.speedKmh)) + " KM/H";
                } else {
                    msg = "Braking: " + std::to_string(static_cast<int>(g.speedKmh)) + " KM/H";
                }
            }
        } else if (cmd == 'a' || cmd == 'd') {
            double dir = (cmd == 'a') ? -1.0 : 1.0;
            if (!g.inCar) {
                g.px = std::max(-13.5, std::min(22.5, g.px + dir * 2.6));
                msg = (cmd == 'a') ? "Stepped left." : "Stepped right.";
            } else {
                g.steering = dir;
                double turnAmt = 1.6 + std::abs(g.speedKmh) * 0.015;
                g.cx = std::max(-11.2, std::min(11.2, g.cx + dir * turnAmt));
                if (std::abs(g.speedKmh) > 150.0) {
                    g.tireHealth = std::max(10.0, g.tireHealth - 0.5);
                    msg = std::string(cmd == 'a' ? "DRIFT LEFT! " : "DRIFT RIGHT! ")
                        + std::to_string(static_cast<int>(g.speedKmh)) + " KM/H";
                } else {
                    msg = (cmd == 'a') ? "Steered left." : "Steered right.";
                }
            }
        } else {
            msg = "Keys: W A S D N E C P Z M F G Q";
        }
    }
    return 0;
}
