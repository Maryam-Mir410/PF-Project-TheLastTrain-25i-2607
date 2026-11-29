#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "util.h"
#include "level.h"
#include <iostream>
#include <cstring>
#include <cstdio>
#include <cstdlib>

static bool invHas(const char inventory[MAX_INVENTORY_CAPACITY], int count, char symbol)
{
    for (int i = 0; i < count; i++) {
        if (inventory[i] == symbol) return true;
    }
    return false;
}

static bool invAdd(char inventory[MAX_INVENTORY_CAPACITY], int& count, char symbol)
{
    if (count >= MAX_INVENTORY_CAPACITY) return false;
    inventory[count] = symbol;
    count++;
    return true;
}

static void invRemove(char inventory[MAX_INVENTORY_CAPACITY], int& count, char symbol)
{
    for (int i = 0; i < count; i++) {
        if (inventory[i] == symbol) {
            for (int j = i; j < count - 1; j++) inventory[j] = inventory[j + 1];
            count--;
            inventory[count] = ENT_NONE;
            return;
        }
    }
}

static const char* inventoryLabel(char symbol)
{
    if (symbol == ENT_CABINET_TRAIN_KEY) return "Train Key";
    return getEntityName(symbol);
}

static void applyCost(int& energy, int& time, int dE, int dT)
{
    energy += dE;
    time += dT;
    if (energy < 0) energy = 0;
    if (time < 0) time = 0;
    if (energy > MAX_ENERGY) energy = MAX_ENERGY;
    if (time > MAX_TIME) time = MAX_TIME;
}

static int findInRoom(const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                      int fi, int ri, int count, char symbol)
{
    for (int i = 0; i < count; i++) {
        if (roomEntities[fi][ri][i] == symbol) return i;
    }
    return -1;
}

static void removeFromRoom(char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int fi, int ri, int& count, int pos)
{
    for (int i = pos; i < count - 1; i++) roomEntities[fi][ri][i] = roomEntities[fi][ri][i + 1];
    count--;
    roomEntities[fi][ri][count] = ENT_NONE;
}

static bool isLift2Floor(int floor)
{
    return floor == 2 || floor == 4 || floor == 5;
}

static bool readLine(char buf[MAX_LINE_LEN])
{
    if (std::cin.getline(buf, MAX_LINE_LEN)) return true;
    if (std::cin.eof()) return false;
    std::cin.clear();
    std::cin.ignore(10000, '\n');
    buf[0] = '\0';
    return true;
}

static void printBar(int value, int maxValue)
{
    int filled = value * 20 / maxValue;
    std::cout << "[";
    for (int i = 0; i < 20; i++) std::cout << (i < filled ? '=' : '-');
    std::cout << "]";
}

static void printLinkRow(int upper)
{
    char row[35];
    for (int i = 0; i < 34; i++) row[i] = ' ';
    row[34] = '\0';

    if (upper == 2 || upper == 3 || upper == 5) {
        row[2] = 'S';
        row[3] = (upper == 2) ? '1' : (upper == 3) ? '2' : '3';
    }
    if (upper == 2) {
        row[10] = 'L';
        row[11] = '1';
        row[18] = 'L';
        row[19] = '1';
    }
    if (upper == 5) {
        row[26] = 'L';
        row[27] = '2';
    }
    if (upper == 4 || upper == 3) row[26] = ':';

    std::cout << "      " << row << "\n";
}

static void showScreen(int playerFloor, int playerRoom, int energy, int time, int score,
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int emergencyTripsLeft,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                       const bool objectives[NUM_OBJECTIVES])
{
    std::cout << "\n================ THE LAST TRAIN ================\n\n";
    std::cout << "        R1      R2      R3      R4\n";
    for (int f = NUM_FLOORS; f >= 1; f--) {
        std::cout << "  F" << f << "  ";
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            char mark = ' ';
            if (f == playerFloor && r == playerRoom) mark = 'P';
            else if (entityCounts[f - 1][r - 1] > 0) mark = '*';
            std::cout << "[ " << mark << " ]";
            if (r < ROOMS_PER_FLOOR) std::cout << " " << horizontalConn[f - 1][r - 1] << " ";
        }
        std::cout << "\n";
        if (f > 1) printLinkRow(f);
    }

    std::cout << "\n  P you   * items here   D door   W window   L locked   # wall\n";
    std::cout << "  S1-S3 stairs   L1 lift 1   L2 lift 2\n\n";

    std::cout << "  Location: F" << playerFloor << "-R" << playerRoom << "\n";
    std::cout << "  Energy: " << energy << "/" << MAX_ENERGY << " ";
    printBar(energy, MAX_ENERGY);
    std::cout << "\n  Time:   " << time << "/" << MAX_TIME << " ";
    printBar(time, MAX_TIME);
    std::cout << "\n  Score:  " << score << "\n";
    if (emergencyTripsLeft > 0) std::cout << "  Emergency lift trips left: " << emergencyTripsLeft << "\n";

    int clues = objectives[OBJ_CLUE_4] + objectives[OBJ_CLUE_2] + objectives[OBJ_CLUE_7];
    std::cout << "  Goals:  Passenger " << (objectives[OBJ_PASSENGER_RESCUED] ? "[X]" : "[ ]")
              << "  Cat " << (objectives[OBJ_CAT_SECURED] ? "[X]" : "[ ]")
              << "  Clues " << clues << "/3"
              << "  Train Key " << (objectives[OBJ_TRAIN_KEY] ? "[X]" : "[ ]") << "\n";

    std::cout << "  Inventory: ";
    if (inventoryCount == 0) std::cout << "(empty)";
    for (int i = 0; i < inventoryCount; i++) {
        std::cout << "[" << inventory[i] << "] " << inventoryLabel(inventory[i]) << "  ";
    }
    std::cout << "\n";
}

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational)
{
    if (targetFloor < 1 || targetFloor > NUM_FLOORS) return false;
    if (targetRoom < 1 || targetRoom > ROOMS_PER_FLOOR) return false;
    if (targetFloor == currentFloor && targetRoom == currentRoom) return false;

    int dE = 0;
    int dT = 0;
    bool allowed = false;
    bool usedEmergencyTrip = false;

    if (targetFloor == currentFloor) {
        int diff = targetRoom - currentRoom;
        if (diff == 1 || diff == -1) {
            int gap = (targetRoom < currentRoom ? targetRoom : currentRoom) - 1;
            char c = horizontalConn[currentFloor - 1][gap];
            if (c == CONN_DOOR) {
                allowed = true;
                dE = COST_MOVE_ORDINARY_ENERGY;
                dT = COST_MOVE_ORDINARY_TIME;
            } else if (c == CONN_WINDOW) {
                allowed = true;
                dE = COST_MOVE_WINDOW_ENERGY;
                dT = COST_MOVE_WINDOW_TIME;
            } else if (c == CONN_LOCKED_DOOR) {
                if (invHas(inventory, inventoryCount, ENT_MASTER_KEY)) {
                    allowed = true;
                    dE = COST_MOVE_ORDINARY_ENERGY;
                    dT = COST_MOVE_ORDINARY_TIME;
                } else {
                    std::cout << "The door is locked. You need the Master Key.\n";
                }
            }
        }
    } else {
        int low = currentFloor < targetFloor ? currentFloor : targetFloor;
        int high = currentFloor < targetFloor ? targetFloor : currentFloor;

        if (currentRoom == 1 && targetRoom == 1 && high - low == 1 && low != 3) {
            allowed = true;
            dE = COST_MOVE_ORDINARY_ENERGY;
            dT = COST_MOVE_ORDINARY_TIME;
        } else if (currentFloor <= 2 && targetFloor <= 2 &&
                   currentRoom >= 2 && currentRoom <= 3 &&
                   targetRoom >= 2 && targetRoom <= 3) {
            allowed = true;
            dE = COST_MOVE_LIFT_ENERGY;
            dT = COST_MOVE_LIFT_TIME;
        } else if (currentRoom == 4 && targetRoom == 4 &&
                   isLift2Floor(currentFloor) && isLift2Floor(targetFloor)) {
            if (lift2Operational) {
                allowed = true;
            } else if (emergencyTripsLeft > 0) {
                allowed = true;
                usedEmergencyTrip = true;
            } else {
                std::cout << "Lift 2 is not working.\n";
            }
            dE = COST_MOVE_LIFT_ENERGY;
            dT = COST_MOVE_LIFT_TIME;
        }
    }

    if (!allowed) return false;

    applyCost(energy, time, dE, dT);
    if (usedEmergencyTrip) emergencyTripsLeft--;
    currentFloor = targetFloor;
    currentRoom = targetRoom;
    std::cout << "You move to F" << currentFloor << "-R" << currentRoom << ".\n";
    return true;
}

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score)
{
    int fi = currentFloor - 1;
    int ri = currentRoom - 1;

    applyCost(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    std::cout << "You search the room...\n";
    if (entityCount == 0) std::cout << "There is nothing here.\n";

    for (int i = 0; i < entityCount; i++) {
        char s = roomEntities[fi][ri][i];
        std::cout << "  [" << s << "] " << getEntityName(s) << "\n";

        if (s == ENT_CLUE_4 && !objectives[OBJ_CLUE_4]) {
            objectives[OBJ_CLUE_4] = true;
            score += SCORE_CLUE_FOUND;
            std::cout << "  -> Clue digit found!\n";
        } else if (s == ENT_CLUE_2 && !objectives[OBJ_CLUE_2]) {
            objectives[OBJ_CLUE_2] = true;
            score += SCORE_CLUE_FOUND;
            std::cout << "  -> Clue digit found!\n";
        } else if (s == ENT_CLUE_7 && !objectives[OBJ_CLUE_7]) {
            objectives[OBJ_CLUE_7] = true;
            score += SCORE_CLUE_FOUND;
            std::cout << "  -> Clue digit found!\n";
        }
    }
    return true;
}

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES])
{
    int fi = currentFloor - 1;
    int ri = currentRoom - 1;

    int pos = findInRoom(roomEntities, fi, ri, entityCount, itemSymbol);
    if (pos == -1) {
        std::cout << "That item is not in this room.\n";
        return false;
    }

    bool bonus = (itemSymbol == ENT_ENERGY_PACK || itemSymbol == ENT_EMERGENCY_TOOLKIT ||
                  itemSymbol == ENT_OBSERVATION_TOKEN);
    bool carry = (itemSymbol == ENT_MASTER_KEY || itemSymbol == ENT_FUSE ||
                  itemSymbol == ENT_LIFT_PASS || itemSymbol == ENT_MEDICAL_KIT ||
                  itemSymbol == ENT_EMERGENCY_CARD || itemSymbol == ENT_CAT_CARRIER);
    bool trainKey = (itemSymbol == ENT_CABINET_TRAIN_KEY);

    if (!bonus && !carry && !trainKey) {
        std::cout << "You can't pick that up.\n";
        return false;
    }
    if (trainKey && !objectives[OBJ_CABINET_UNLOCKED]) {
        std::cout << "The cabinet is locked.\n";
        return false;
    }
    if (!bonus && inventoryCount >= MAX_INVENTORY_CAPACITY) {
        std::cout << "Your inventory is full.\n";
        return false;
    }

    removeFromRoom(roomEntities, fi, ri, entityCount, pos);

    if (bonus) {
        if (itemSymbol == ENT_ENERGY_PACK) applyCost(energy, time, BONUS_ENERGY_PACK, 0);
        else if (itemSymbol == ENT_EMERGENCY_TOOLKIT) applyCost(energy, time, BONUS_EMERGENCY_TOOLKIT, 0);
        else applyCost(energy, time, 0, BONUS_OBSERVATION_TOKEN);
        std::cout << "You used the " << getEntityName(itemSymbol) << ".\n";
        return true;
    }

    invAdd(inventory, inventoryCount, itemSymbol);
    applyCost(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);

    if (itemSymbol == ENT_MASTER_KEY) {
        objectives[OBJ_MASTER_KEY] = true;
        score += SCORE_KEY_COLLECT;
    } else if (itemSymbol == ENT_FUSE) {
        objectives[OBJ_FUSE_COLLECTED] = true;
    } else if (itemSymbol == ENT_LIFT_PASS) {
        objectives[OBJ_LIFT_PASS] = true;
        score += SCORE_LIFT_PASS;
    } else if (itemSymbol == ENT_CAT_CARRIER) {
        objectives[OBJ_CAT_CARRIER] = true;
    } else if (trainKey) {
        objectives[OBJ_TRAIN_KEY] = true;
        score += SCORE_TRAIN_KEY;
    }

    std::cout << "You collected the " << inventoryLabel(itemSymbol) << ".\n";
    return true;
}

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES])
{
    if (!invHas(inventory, inventoryCount, itemSymbol)) {
        std::cout << "You don't have that item.\n";
        return false;
    }

    if (itemSymbol == ENT_MEDICAL_KIT) {
        if (currentFloor != 4 || currentRoom != 1) {
            std::cout << "There is nobody to treat here.\n";
            return false;
        }
        invRemove(inventory, inventoryCount, ENT_MEDICAL_KIT);
        objectives[OBJ_PASSENGER_RESCUED] = true;
        score += SCORE_RESCUE_PASSENGER;
        std::cout << "You treated the passenger. Passenger rescued!\n";
    } else if (itemSymbol == ENT_FUSE) {
        if (currentFloor != 3 || currentRoom != 4) {
            std::cout << "The control panel is in F3-R4.\n";
            return false;
        }
        invRemove(inventory, inventoryCount, ENT_FUSE);
        objectives[OBJ_FUSE_INSTALLED] = true;
        score += SCORE_INSTALL_FUSE;
        std::cout << "You installed the fuse in the control panel.\n";
    } else if (itemSymbol == ENT_CAT_CARRIER) {
        if (currentFloor != 3 || currentRoom != 3) {
            std::cout << "The cat is in F3-R3.\n";
            return false;
        }
        invRemove(inventory, inventoryCount, ENT_CAT_CARRIER);
        objectives[OBJ_CAT_SECURED] = true;
        score += SCORE_SECURE_CAT;
        std::cout << "You secured the cat. Cat rescued!\n";
    } else if (itemSymbol == ENT_CABINET_TRAIN_KEY) {
        if (currentFloor != 5 || currentRoom != 2) {
            std::cout << "The train is at F5-R2.\n";
            return false;
        }
        if (!objectives[OBJ_PASSENGER_RESCUED] || !objectives[OBJ_CAT_SECURED]) {
            std::cout << "You can't leave without the passenger and the cat.\n";
            return false;
        }
        invRemove(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY);
        objectives[OBJ_TRAIN_PREPARED] = true;
        score += SCORE_PREPARE_TRAIN;
        std::cout << "You started the train and boarded it!\n";
    } else if (itemSymbol == ENT_MASTER_KEY) {
        std::cout << "The Master Key works automatically at the locked door.\n";
        return false;
    } else {
        std::cout << "You can't use that.\n";
        return false;
    }

    applyCost(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
    return true;
}

bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount)
{
    if (currentFloor != 5 || currentRoom != 1) {
        std::cout << "There is no cabinet here.\n";
        return false;
    }
    if (findInRoom(roomEntities, currentFloor - 1, currentRoom - 1, entityCount, ENT_CABINET_TRAIN_KEY) == -1) {
        std::cout << "The cabinet is empty.\n";
        return false;
    }
    if (objectives[OBJ_CABINET_UNLOCKED]) {
        std::cout << "The cabinet is already unlocked.\n";
        return false;
    }
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        std::cout << "You haven't found all the clue digits yet.\n";
        return false;
    }
    if (strcmp(code, "427") != 0) {
        std::cout << "Wrong code.\n";
        return false;
    }

    objectives[OBJ_CABINET_UNLOCKED] = true;
    score += SCORE_CABINET_UNLOCK;
    std::cout << "Click! The cabinet opens. Collect the Train Key with: collect ^\n";
    return true;
}

bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES])
{
    if (objectives[OBJ_MISSION_WON]) return true;
    if (energy <= 0 || time <= 0) return true;
    return false;
}

void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    char buf[MAX_LINE_LEN];

    bool started = false;
    while (!started) {
               std::cout << "Choose your starting room (floor 1-5, room 1-4), e.g. 1 4, or type load: ";
        if (!readLine(buf)) return;
        if (strcmp(buf, "load") == 0) {
            if (loadGameStateFromFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score,
                                      inventory, inventoryCount, objectives, emergencyTripsLeft,
                                      roomEntities, entityCounts)) {
                started = true;
            } else {
                std::cout << "No saved game found.\n";
            }
            continue;
        }
        int f = 0;
        int r = 0;
        if (sscanf(buf, "%d %d", &f, &r) == 2 && validateStartingRoom(f, r, horizontalConn)) {
            playerFloor = f;
            playerRoom = r;
            started = true;
        } else {
            std::cout << "Invalid room. Try again.\n";
        }
    }

    std::cout << "\033[2J\033[H";
    showScreen(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, emergencyTripsLeft, horizontalConn, entityCounts, objectives);

    bool running = true;
    while (running) {
        std::cout << "\nCommand (help for list): ";
        if (!readLine(buf)) break;

        char cmd[32] = "";
        char arg1[32] = "";
        char arg2[32] = "";
        int n = sscanf(buf, "%31s %31s %31s", cmd, arg1, arg2);
        if (n < 1) continue;

        std::cout << "\033[2J\033[H";

        int fi = playerFloor - 1;
        int ri = playerRoom - 1;
        bool ok = false;

        if (strcmp(cmd, "move") == 0) {
            if (n < 3) {
                std::cout << "Usage: move <floor> <room>\n";
            } else {
                ok = handleMoveCommand(atoi(arg1), atoi(arg2), playerFloor, playerRoom,
                                       energy, time, horizontalConn, inventory, inventoryCount,
                                       emergencyTripsLeft, objectives[OBJ_LIFT2_ACTIVE]);
                if (!ok) std::cout << "You can't go there.\n";
            }
        } else if (strcmp(cmd, "inspect") == 0) {
            handleInspectCommand(playerFloor, playerRoom, energy, time, roomEntities,
                                 entityCounts[fi][ri], objectives, score);
        } else if (strcmp(cmd, "collect") == 0) {
            if (n < 2) {
                std::cout << "Usage: collect <symbol>\n";
            } else {
                ok = handleCollectCommand(arg1[0], playerFloor, playerRoom, energy, time, score,
                                          roomEntities, entityCounts[fi][ri],
                                          inventory, inventoryCount, objectives);
                if (ok && arg1[0] == ENT_EMERGENCY_CARD) emergencyTripsLeft = MAX_EMERGENCY_TRIPS;
            }
        } else if (strcmp(cmd, "use") == 0) {
            if (n < 2) {
                std::cout << "Usage: use <symbol>\n";
            } else {
                handleUseCommand(arg1[0], playerFloor, playerRoom, energy, time, score,
                                 inventory, inventoryCount, objectives);
            }
        } else if (strcmp(cmd, "unlock") == 0) {
            if (n < 2) {
                std::cout << "Usage: unlock <code>\n";
            } else {
                ok = handleUnlockCabinetCommand(arg1, playerFloor, playerRoom, objectives, score,
                                                roomEntities, entityCounts[fi][ri]);
                if (ok) applyCost(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
            }
               } else if (strcmp(cmd, "save") == 0) {
            if (saveGameStateToFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score,
                                    inventory, inventoryCount, objectives, emergencyTripsLeft,
                                    roomEntities, entityCounts)) std::cout << "Game saved.\n";
            else std::cout << "Could not save the game.\n";
        } else if (strcmp(cmd, "load") == 0) {
            if (loadGameStateFromFile("out/savegame.txt", playerFloor, playerRoom, energy, time, score,
                                      inventory, inventoryCount, objectives, emergencyTripsLeft,
                                      roomEntities, entityCounts)) std::cout << "Game loaded.\n";
            else std::cout << "No saved game found.\n";
        } else if (strcmp(cmd, "help") == 0) {
            std::cout << "Commands:\n";
            std::cout << "  move <floor> <room>   inspect   collect <symbol>\n";
            std::cout << "  use <symbol>          unlock <code> save load quit\n";
        } else if (strcmp(cmd, "quit") == 0) {
            std::cout << "Game ended by player.\n";
            running = false;
        } else {
            std::cout << "Unknown command. Type help.\n";
        }

        objectives[OBJ_LIFT2_ACTIVE] = objectives[OBJ_FUSE_INSTALLED] && objectives[OBJ_LIFT_PASS];

        if (objectives[OBJ_TRAIN_PREPARED] && !objectives[OBJ_MISSION_WON]) {
            objectives[OBJ_MISSION_WON] = true;
            score += SCORE_MISSION_VICTORY;
        } else if (!objectives[OBJ_MISSION_WON] && (energy <= 0 || time <= 0)) {
            objectives[OBJ_MISSION_FAILED] = true;
        }

        showScreen(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, emergencyTripsLeft, horizontalConn, entityCounts, objectives);

        if (checkEndConditions(energy, time, objectives)) {
            if (objectives[OBJ_MISSION_WON]) std::cout << "\n*** MISSION COMPLETE! ***\n";
            else std::cout << "\n*** MISSION FAILED: you ran out of energy or time. ***\n";
                        running = false;
        }
    }

    writeGameSummaryReport("out/game_summary.txt", score, energy, time, objectives, objectives[OBJ_MISSION_WON]);
}
