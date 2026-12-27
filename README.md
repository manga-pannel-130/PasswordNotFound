# Password Not Found

Help FAFA and FIFI survive five days in an enchanted forest. Gather supplies before dusk and collect the letters for tomorrow's password at night.

## Play

The browser version is in `PasswordNotFound-itch.zip`. Extract it and run `python3 -m http.server 8000` inside the extracted folder, then open http://localhost:8000.

Use WASD to move, arrow keys to aim, Space to shoot or skip dialogue, E to interact, Enter to advance dialogue and Esc to pause. Stand still for two seconds for a hint from the wind.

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
