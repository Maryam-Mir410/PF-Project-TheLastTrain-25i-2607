#include "level.h"
#include "util.h"
#include <fstream>
#include <cstring>
#include <cstdlib>


bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int g = 0; g < ROOMS_PER_FLOOR - 1; g++) horizontalConn[f][g] = CONN_NONE;
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) roomEntities[f][r][e] = ENT_NONE;
        }
    }

    char line[MAX_LINE_LEN];
    char entLine[MAX_LINE_LEN];
    int floorsRead = 0;

    while (floorsRead < NUM_FLOORS && file.getline(line, MAX_LINE_LEN)) {
        if (strstr(line, "-R4") == NULL) continue;

        int col[ROOMS_PER_FLOOR];
        bool ok = true;
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            char tag[4] = "-R1";
            tag[2] = '1' + r;
            char* p = strstr(line, tag);
            if (p == NULL) { ok = false; break; }
            col[r] = (p - line) - 2;
        }
        if (!ok) continue;

        int floor = line[col[0] + 1] - '0';
        if (floor < 1 || floor > NUM_FLOORS) continue;
        int fi = floor - 1;

        for (int g = 0; g < ROOMS_PER_FLOOR - 1; g++) {
            int i = col[g] + 5;
            while (i < col[g + 1] && line[i] == ' ') i++;
            char c = CONN_NONE;
            if (i < col[g + 1]) {
                c = line[i];
                if (c == 'L' && line[i + 1] == '1') c = CONN_NONE;
                if (c != CONN_DOOR && c != CONN_WINDOW && c != CONN_LOCKED_DOOR && c != CONN_SOLID_WALL) c = CONN_NONE;
            }
            horizontalConn[fi][g] = c;
        }

        if (!file.getline(entLine, MAX_LINE_LEN)) break;
        int len = strlen(entLine);
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            for (int i = col[r]; i < col[r] + 10 && i < len; i++) {
                char c = entLine[i];
                if (c != ' ' && c != '|' && entityCounts[fi][r] < MAX_ENTITIES_PER_ROOM) {
                    roomEntities[fi][r][entityCounts[fi][r]] = c;
                    entityCounts[fi][r]++;
                }
            }
        }
        floorsRead++;
    }

    file.close();
    return floorsRead == NUM_FLOORS;
}

bool validateStartingRoom(int startFloor, int startRoom,
                          const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1])
{
    if (startFloor < 1 || startFloor > NUM_FLOORS) return false;
    if (startRoom < 1 || startRoom > ROOMS_PER_FLOOR) return false;
    if (horizontalConn == NULL) return false;
    return true;
}

const char* getEntityName(char s)
{
    switch (s) {
        case ENT_MASTER_KEY: return "Master Key";
        case ENT_ENERGY_PACK: return "Energy Pack";
        case ENT_EMERGENCY_TOOLKIT: return "Emergency Toolkit";
        case ENT_CLUE_4: return "Clue Digit 4";
        case ENT_CLUE_2: return "Clue Digit 2";
        case ENT_CLUE_7: return "Clue Digit 7";
        case ENT_FUSE: return "Fuse";
        case ENT_CAT: return "Cat";
        case ENT_CONTROL_PANEL: return "Control Panel";
        case ENT_LIFT_PASS: return "Lift Pass";
        case ENT_PASSENGER: return "Injured Passenger";
        case ENT_MEDICAL_KIT: return "Medical Kit";
        case ENT_EMERGENCY_CARD: return "Emergency Access Card";
        case ENT_CABINET_TRAIN_KEY: return "Cabinet";
        case ENT_CAT_CARRIER: return "Cat Carrier";
        case ENT_OBSERVATION_TOKEN: return "Observation Token";
        default: return "Unknown";
        }
        
        
    }
    bool loadInitialState(const char* filename,
                      int& playerFloor, int& playerRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft)
{
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    playerFloor = 1;
    playerRoom = 1;
    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    emergencyTripsLeft = 0;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = false;

    char line[MAX_LINE_LEN];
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

        if (strcmp(line, "INITIAL_ENERGY") == 0) energy = atoi(value);
        else if (strcmp(line, "INITIAL_TIME") == 0) time = atoi(value);
        else if (strcmp(line, "INITIAL_SCORE") == 0) score = atoi(value);
        else if (strcmp(line, "PASSENGER_RESCUED") == 0) objectives[OBJ_PASSENGER_RESCUED] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "CAT_RESCUED") == 0) objectives[OBJ_CAT_SECURED] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "CABINET_UNLOCKED") == 0) objectives[OBJ_CABINET_UNLOCKED] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "TRAIN_KEY_COLLECTED") == 0) objectives[OBJ_TRAIN_KEY] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "FUSE_INSTALLED") == 0) objectives[OBJ_FUSE_INSTALLED] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "LIFT_PASS_COLLECTED") == 0) objectives[OBJ_LIFT_PASS] = (strcmp(value, "YES") == 0);
        else if (strcmp(line, "TRAIN_PREPARED") == 0) objectives[OBJ_TRAIN_PREPARED] = (strcmp(value, "YES") == 0);
    }

    if (energy < 0) energy = 0;
    if (energy > MAX_ENERGY) energy = MAX_ENERGY;
    if (time < 0) time = 0;
    if (time > MAX_TIME) time = MAX_TIME;

    file.close();
    return true;

}
