#include <iostream>
#include <string>
#include <vector>

int main() {
    std::string region = "SF Vice City Metro";
    std::string vehicle = "Starter Sedan (1000)";
    int cash = 2500, stars = 0, mission = 1;
    std::vector<std::string> regions = {
        "SF Vice City Metro", "Alpine Canyon & Giant Dam",
        "Krestonia Outlaw Badlands", "Luxury Bungalow Peninsula",
        "Desert Airport Hub", "Fortified Military Sector",
        "Outer Coastal Towns"
    };

    std::cout << "\n=== THE M.Kz STUDIO ===\n";
    std::cout << "SAN FRANCISCO VICE CITY (C++ Build)\n";
    std::cout << "Lead: Solaria | Crew: Zain & Maya | Villain: Devil\n";

    while (true) {
        std::cout << "\n[" << region << "] Car: " << vehicle
                  << " | $" << cash << " | Stars: " << stars
                  << " | Mission: M" << mission << "/100\n";
        std::cout << "1. Next Mission  2. Travel  3. Enter Code  4. Raid Army Base  5. Exit\n> ";
        int c;
        if (!(std::cin >> c)) break;

        if (c == 1) {
            if (mission == 100) {
                std::cout << "M100: Fall of the Devil! Devil defeated! +$1,000,000!\n";
                cash += 1000000; mission++;
            } else if (mission < 100) {
                int r = 2000 + mission * 1000;
                cash += r;
                std::cout << "Mission M" << mission << " Complete! +$" << r << "\n";
                mission++;
            } else {
                std::cout << "Campaign Complete! Enjoy free roam.\n";
            }
        } else if (c == 2) {
            for (size_t i = 0; i < regions.size(); ++i)
                std::cout << i + 1 << ". " << regions[i] << "\n";
            int r; std::cin >> r;
            if (r >= 1 && r <= 7) region = regions[r - 1];
        } else if (c == 3) {
            std::cout << "Code (1002 Turbo, 1650 Tank, 9999 Clear Stars): ";
            int code; std::cin >> code;
            if (code == 1002) vehicle = "Sports Coupe Turbo (1002)";
            else if (code == 1650) vehicle = "Military 120mm Tank (1650)";
            else if (code == 9999) stars = 0;
            else if (code >= 1000 && code <= 1922) vehicle = "Vehicle #" + std::to_string(code);
            else std::cout << "Invalid code.\n";
        } else if (c == 4) {
            vehicle = "Military 120mm Tank (1650)";
            stars = (stars < 5) ? stars + 2 : 5;
            cash += 5000;
            std::cout << "Stole the 120mm Tank from the Army Base! +$5,000\n";
        } else if (c == 5) {
            break;
        }
    }
    return 0;
}
