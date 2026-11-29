#include "logger.h"
#include "util.h"
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdio>

static const char* OBJECTIVE_NAMES[OBJ_TRAIN_PREPARED + 1] = {
    "Master Key collected",
    "Clue digit 4 found",
    "Clue digit 2 found",
    "Clue digit 7 found",
    "Cabinet unlocked",
    "Train Key acquired",
    "Fuse collected",
    "Fuse installed",
    "Lift Pass collected",
    "Lift 2 active",
    "Passenger rescued",
    "Cat Carrier collected",
    "Cat secured",
    "Train prepared and boarded"
};

bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    std::ofstream file(filename);
    if (!file.is_open()) return false;

    file << "PLAYER_FLOOR: " << playerFloor << "\n";
    file << "PLAYER_ROOM: " << playerRoom << "\n";
    file << "ENERGY: " << energy << "\n";
    file << "TIME: " << time << "\n";
    file << "SCORE: " << score << "\n";
    file << "EMERGENCY_TRIPS: " << emergencyTripsLeft << "\n";

    file << "INVENTORY: ";
    for (int i = 0; i < inventoryCount; i++) file << inventory[i];
    file << "\n";

    file << "OBJECTIVES: ";
    for (int i = 0; i < NUM_OBJECTIVES; i++) file << (objectives[i] ? '1' : '0');
    file << "\n";

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            file << "ROOM " << f + 1 << " " << r + 1 << ": ";
            for (int e = 0; e < entityCounts[f][r]; e++) file << roomEntities[f][r][e];
            file << "\n";
        }
    }

    file.close();
    return true;
}

bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    int fl = 0;
    int rm = 0;
    int en = 0;
    int tm = 0;
    int sc = 0;
    int trips = 0;
    int invCount = 0;
    char inv[MAX_INVENTORY_CAPACITY];
    bool obj[NUM_OBJECTIVES];
    char ents[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int counts[NUM_FLOORS][ROOMS_PER_FLOOR];

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inv[i] = ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; i++) obj[i] = false;
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            counts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) ents[f][r][e] = ENT_NONE;
        }
    }

    char line[MAX_LINE_LEN];
    int roomsRead = 0;

    while (file.getline(line, MAX_LINE_LEN)) {
        char* colon = strchr(line, ':');
        if (colon == NULL) continue;
        *colon = '\0';
        char* value = colon + 1;
        while (*value == ' ') value++;
        int n = strlen(value);
        while (n > 0 && (value[n - 1] == '\r' || value[n - 1] == ' ')) {
            value[n - 1] = '\0';
            n--;
        }

        if (strcmp(line, "PLAYER_FLOOR") == 0) fl = atoi(value);
        else if (strcmp(line, "PLAYER_ROOM") == 0) rm = atoi(value);
        else if (strcmp(line, "ENERGY") == 0) en = atoi(value);
        else if (strcmp(line, "TIME") == 0) tm = atoi(value);
        else if (strcmp(line, "SCORE") == 0) sc = atoi(value);
        else if (strcmp(line, "EMERGENCY_TRIPS") == 0) trips = atoi(value);
        else if (strcmp(line, "INVENTORY") == 0) {
            if (n > MAX_INVENTORY_CAPACITY) n = MAX_INVENTORY_CAPACITY;
            for (int i = 0; i < n; i++) inv[i] = value[i];
            invCount = n;
        } else if (strcmp(line, "OBJECTIVES") == 0) {
            for (int i = 0; i < NUM_OBJECTIVES && value[i] != '\0'; i++) obj[i] = (value[i] == '1');
        } else if (strncmp(line, "ROOM ", 5) == 0) {
            int f = 0;
            int r = 0;
            if (sscanf(line + 5, "%d %d", &f, &r) == 2 &&
                f >= 1 && f <= NUM_FLOORS && r >= 1 && r <= ROOMS_PER_FLOOR) {
                if (n > MAX_ENTITIES_PER_ROOM) n = MAX_ENTITIES_PER_ROOM;
                for (int i = 0; i < n; i++) ents[f - 1][r - 1][i] = value[i];
                counts[f - 1][r - 1] = n;
                roomsRead++;
            }
        }
    }
    file.close();

    if (fl < 1 || fl > NUM_FLOORS || rm < 1 || rm > ROOMS_PER_FLOOR) return false;
    if (roomsRead != TOTAL_ROOMS) return false;
    if (en < 0) en = 0;
    if (en > MAX_ENERGY) en = MAX_ENERGY;
    if (tm < 0) tm = 0;
    if (tm > MAX_TIME) tm = MAX_TIME;

    playerFloor = fl;
    playerRoom = rm;
    energy = en;
    time = tm;
    score = sc;
    emergencyTripsLeft = trips;
    inventoryCount = invCount;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = inv[i];
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = obj[i];
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = counts[f][r];
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) roomEntities[f][r][e] = ents[f][r][e];
        }
    }
    return true;
}

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES], bool victory)
{
    std::ofstream file(filename);
    if (!file.is_open()) return;

    file << "THE LAST TRAIN - GAME SUMMARY\n";
    file << "=============================\n";
    file << "Result: " << (victory ? "VICTORY" : "DEFEAT") << "\n";
    file << "Final Score: " << score << "\n";
    file << "Remaining Energy: " << remainingEnergy << "\n";
    file << "Remaining Time: " << remainingTime << "\n";
    file << "\nObjectives:\n";
    for (int i = 0; i <= OBJ_TRAIN_PREPARED; i++) {
        file << "  [" << (objectives[i] ? "X" : " ") << "] " << OBJECTIVE_NAMES[i] << "\n";
    }

    file.close();
}
