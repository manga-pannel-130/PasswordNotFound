# Password Not Found

Help FAFA and FIFI survive three days in an enchanted forest. Gather supplies before dusk and collect the letters for tomorrow's password at night.

Each morning lasts 60 seconds. Collect water and firewood every day. Hunt three ducks and three deer on Days 1 and 3. On Day 2, visit the forest manager at the southwest edge instead. Return to the clearing before dark.

## Play

[Play in your browser](https://manga-pannel-130.github.io/PasswordNotFound/)

The browser version is in `PasswordNotFound-itch.zip`. Extract it and run `python3 -m http.server 8000` inside the extracted folder, then open http://localhost:8000.

Use WASD to move. Aim with the mouse and left-click to shoot, or use the arrow keys and Space. Hold either fire control to keep shooting. Press E to interact, Enter to advance dialogue, Space to skip a scene and Esc to pause. Stand still for one second for a hint from the wind.

## Build

For Linux with raylib 6.2 installed, run from the project root:

```sh
g++ -std=c++17 -O2 main.cpp -o main -lraylib
./main
```

For the web build, activate Emscripten and use a clean raylib 6.2 source tree with make and zip installed:

```sh
RAYLIB_SRC=/path/to/raylib/src bash build-web.sh
```
