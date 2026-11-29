# The Last Train

CS-1002 Programming Fundamentals semester project. A deterministic text-based rescue game in C++ (no classes, no structs).

## Build

g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train

## Run

./last_train

Enter a starting room (for example `4 2`), or type `load` to resume a saved game.
Commands: move <floor> <room>, inspect, collect <symbol>, use <symbol>, unlock <code>, save, load, help, quit.

## Verify determinism

./last_train < data/test_win.txt > out/run1_console.txt
cp out/game_summary.txt out/summary_run1.txt
./last_train < data/test_win.txt > out/run2_console.txt
cp out/game_summary.txt out/summary_run2.txt
diff out/run1_console.txt out/run2_console.txt
diff out/summary_run1.txt out/summary_run2.txt

Both diff commands print nothing, because the outputs are identical.
The winning run ends with Final Score 480, Remaining Energy 29, Remaining Time 7.

## Files

- data/building.txt: ASCII map (read at launch, never overwritten)
- data/initial-state.txt: starting resources and flags
- out/savegame.txt: saved game state
- out/game_summary.txt: final report written when the game ends
