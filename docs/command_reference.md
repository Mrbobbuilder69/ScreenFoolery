# Command reference

## Everyday loop
1. Edit code in Fresh.
2. **F5** to compile. Errors show in the bottom "Arduino" pane, and as red underlines in the code.
3. **F7** to upload to the board.
4. **Shift+F7** to open the serial monitor. **Ctrl+]** to get back to your code. **Shift+F7** again to close it.

---

## Arduino commands in Fresh
Open the command palette with **Ctrl+P** and type `Arduino` to see them all.
They act on the sketch that holds the file you have open (the folder with `<folder name>.ino` in it).

| Key | Command | What it does |
|---|---|---|
| F5 | Arduino: Compile | Saves all files and compiles. Also updates autocomplete when you add files or libraries. |
|  | Arduino: Clean Compile | Throws away cached build files and compiles from scratch. Try it when a build acts strangely. |
| F7 | Arduino: Upload | Saves, compiles and flashes the board. Closes the serial monitor first (it blocks the port) and reopens it afterwards. |
| Shift+F7 | Arduino: Serial Monitor | Opens or closes the serial monitor in a pane on the right. |
|  | Arduino: Set Baud Rate | Monitor speed (default 115200). Must match `Serial.begin(...)` in your sketch. |
|  | Arduino: Choose Port | Pick the USB port by hand. Normally it is found automatically and remembered. |
|  | Arduino: List Boards | Shows what is plugged in and on which port. |
|  | Arduino: Board Details | Info about the board type (GIGA): options, programmers, etc. |
|  | Arduino: Search Libraries | Search the library index (e.g. `ssd1306`, `oled`). |
|  | Arduino: Install Library | Install by exact name from the search. Press F5 afterwards so autocomplete knows about it. |
|  | Arduino: Installed Libraries | List what is installed. |
|  | Arduino: Update Cores and Libraries | Update board support and all libraries. |
|  | Arduino: New Sketch | Creates a new sketch folder next to this one, set up for autocomplete. |
|  | Arduino: Refresh Autocomplete | Restarts autocomplete for `.h`/`.cpp` files. Use it if Arduino names suddenly show as errors. |
|  | Arduino: Terminal in Sketch Folder | Opens a shell (normal terminal) in the sketch folder. |

The board type is the GIGA (`arduino:mbed_giga:giga`) unless the sketch has a `sketch.yaml` with a `default_fqbn:` line.

### Changing the keys
Command palette → **Keybinding Editor**, search `arduino`. Or edit `keybindings` in `~/.config/fresh/config.json`:
```json
{ "chord": "C-b", "action": "arduino_compile", "when": "normal" }
```
`C-` is Ctrl, `M-` is Alt, `S-` is Shift. Action names are the `arduino_...` names in `~/.config/fresh/init.ts`. Restart Fresh after editing by hand.

---

## Fresh essentials
| Key | Does |
|---|---|
| Ctrl+P | Command palette: find any command by name |
| Ctrl+S / Ctrl+Q | Save / quit |
| Ctrl+Z / Ctrl+Y | Undo / redo |
| Ctrl+F | Find in file |
| Ctrl+R | Find and replace |
| Ctrl+G | Go to line number |
| Ctrl+/ | Comment / uncomment line |
| Ctrl+B | Show / hide the file tree. Ctrl+E jumps into it |
| Ctrl+PageUp / PageDown | Previous / next open file |
| Ctrl+Space | Autocomplete suggestions (Tab accepts, Esc closes) |
| Alt+K | Show docs for the thing under the cursor |
| F12 | Go to definition (e.g. see how `digitalWrite` is written) |
| Shift+F12 | Find all uses |
| Alt+Left | Jump back to where you were |
| F2 | Rename a variable/function everywhere |
| F8 | Jump to the next error |
| Alt+. | Quick fixes for the error under the cursor |
| Ctrl+] | Leave a terminal pane (serial monitor, shell) and go back to the editor |

If a key doesn't work, your terminal app may be swallowing it: command palette → **Event Debug** shows what Fresh receives. Every action is also in the command palette, so you never *need* the key.

### Panes
- Click a pane to focus it. Close a pane's file/terminal with the command palette → **Close**.
- Panes can be resized by dragging the divider.

---

## arduino-cli by hand
Same things the Fresh commands do, for running in a terminal. Run them from inside the sketch folder (`.` means "this folder").
Replace `/dev/cu.usbmodemXXXX` with the port from `board list`.

```sh
# What's plugged in, and on which port
arduino-cli board list

# Compile
arduino-cli compile --fqbn arduino:mbed_giga:giga --build-path build .

# Upload an already compiled sketch
arduino-cli upload -p /dev/cu.usbmodemXXXX --fqbn arduino:mbed_giga:giga --build-path build .

# Compile and upload at once
arduino-cli compile --upload -p /dev/cu.usbmodemXXXX --fqbn arduino:mbed_giga:giga --build-path build .

# Serial monitor (Ctrl+C to quit)
arduino-cli monitor -p /dev/cu.usbmodemXXXX -c baudrate=115200

# Libraries
arduino-cli lib search ssd1306
arduino-cli lib install "Adafruit SSD1306"
arduino-cli lib list
arduino-cli lib uninstall "Adafruit SSD1306"

# Board support (cores)
arduino-cli core list                 # installed board packages
arduino-cli update                    # refresh the package/library index
arduino-cli upgrade                   # upgrade installed cores and libraries

# New sketch
arduino-cli sketch new ~/Documents/Projects/Ardunio/MySketch

# Save the board type in the sketch so you can drop --fqbn
arduino-cli board attach --fqbn arduino:mbed_giga:giga .
```

Tip: add `--verbose` (or `-v`) to any command to see exactly what it's doing.

---

## Terminal basics (zsh on macOS)
| Command | Does |
|---|---|
| `pwd` | Print the folder you're in |
| `ls` / `ls -la` | List files / including hidden ones (names starting with `.`) |
| `cd Folder` | Go into a folder. `cd ..` goes up one, `cd ~` goes home, `cd -` goes back to the previous folder |
| `mkdir name` | Make a folder |
| `touch file.h` | Make an empty file |
| `cp a b` / `mv a b` | Copy / move or rename (`cp -r` for folders) |
| `rm file` / `rm -r folder` | Delete. **No bin, no undo.** |
| `cat file` | Print a file. `less file` to scroll through it (`q` quits) |
| `open .` | Open the current folder in Finder |
| `fresh file.ino` | Open a file in Fresh (`fresh .` opens the folder) |
| `grep -rn "text" .` | Search for text in all files here |
| `which name` | Where a program lives (e.g. `which arduino-cli`) |
| `man name` / `name --help` | Manual / help for a command (`q` quits `man`) |
| `clear` | Clear the screen (or Cmd+K in iTerm) |

**Keys that save time**
- **Tab**: completes file and folder names. Press it constantly.
- **Up arrow**: previous commands. **Ctrl+R**: search your command history.
- **Ctrl+C**: stop the running program (e.g. a serial monitor).
- **Ctrl+A / Ctrl+E**: jump to start / end of the line.
- Paths with spaces need quotes: `cd "My Folder"`.
- `~` means your home folder (`/Users/Etienne`).

---

## Optional: git (saving versions of your project)
Lets you snapshot the project and go back if you break something.
```sh
git init                      # once, in the sketch folder
echo build/ > .gitignore      # don't save build output
git add .                     # stage all changes
git commit -m "Bitbash init"  # save a snapshot with a message
git status                    # what's changed since the last snapshot
git log --oneline             # list snapshots
git diff                      # see exactly what changed
```

---

## How the setup works (for when something breaks)
| File | Role |
|---|---|
| `~/.config/fresh/init.ts` | The Arduino commands (TypeScript). `fresh --cmd init check` checks it for mistakes. |
| `~/.config/fresh/config.json` | Fresh settings: key bindings, language servers. |
| `.clangd` (in the sketch) | Tells clangd (autocomplete for `.h`/`.cpp`) to read `.clangd-db/compile_commands.json`. |
| `.clangd-db/` (in the sketch) | A stable copy of the build's compile settings for clangd. Fresh's F5/F7 commands update it; safe to delete. |
| `build/` (in the sketch) | Compile output. Safe to delete; F5 recreates it. |

- `.ino` files get autocomplete from `arduino-language-server`; `.h`/`.cpp` files from `clangd`.
- `.h`/`.cpp` files must `#include <Arduino.h>` to use Arduino functions (`.ino` files get it automatically).
- **Autocomplete in a .h/.cpp says `Arduino.h` not found, or `Serial`/`HIGH` are "undeclared"?** Press F5, then run **Arduino: Refresh Autocomplete**. (Why: clangd needs the compile settings in `build/compile_commands.json`, but `arduino-cli` deletes and rewrites that file on every compile, and clangd gives up on it when it disappears. So clangd reads the copy in `.clangd-db/` instead, which only F5/F7 in Fresh update. Compiling from a plain terminal won't update it, so new files/libraries need F5 or Refresh Autocomplete in Fresh.)
- **Upload says port busy?** Close the serial monitor (Shift+F7), or anything else using the board (Arduino IDE).
- **No board found?** Try another USB cable (some are charge-only), then Arduino: List Boards. For a stuck GIGA, double-press the reset button to force upload mode and upload again.
