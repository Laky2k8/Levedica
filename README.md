# Levedica

Levedia (spelled Lev-ay-dicka) is a WIP strategy game for the Nintendo Wii. You can select a country, and conquer the world! ...or atleast the part of it that's on the map :)


## Prerequisites to running
You must have a formatted SD card in your Wii (or your emulator) with a map.png and map.csv (these are the map files themselves), as well as a states.csv and countries.csv (this is the scenario). I'll add an example map and scenario, but you can make it yourself:

- Map files: Convert using https://github.com/Laky2k8/geojson2bitmap from an EPSG:3035 format GeoJSON map
- Scenario files: No editor yet, coming soon (hopefully)


## Controls
- UP and DOWN: Move in the country selection menu
- A: `Select` in the country selection menu, state info ingame
- B: Paints the selected province to your color, the `Conquer` button basically


## How to build

Step 0: Make sure you have the Wii homebrew development libraries and SDK installed

Step 1: Clone the repository

Step 2: run `make`

Step 3: The game is waiting for you under `Levedica.elf`!


## How to run on an actual Wii

You will need a modded Wii with the Homebrew Channel installed, as well as a FAT32 SD card for the game and game files; You should already have this if you have a modded Wii. (USB support coming soon maybe?)

1. Download `Levedica_<latest release>.zip` from Releases.
2. Take the SD card out of your Wii and plug it into your PC.
3. Unzip Levedica to the root directory of the SD card in this way:
   - There should be a `/levedica` folder in the root directory containing the map and scenario.
   - `/apps` in the root directory should contain a `/levedica` folder containing the `boot.dol` executable, the icon and the `meta.xml`.
4. Plug the SD card back into the Wii.
5. Open the Homebrew Channel.
6. Select Levedica and press `Load`.
7. Have fun!

The game is confirmed working on a real-life, physical Wii RVL-001 model. I do not have access to any other Wii models, so I cannot confirm if it works or works as intended on Wii Minis or the Wii U virtual Wii system.
Tests and bug reports are welcomed! :)


## Screenshots

<img width="2312" height="1342" alt="image" src="https://github.com/user-attachments/assets/88408b65-16b7-4f01-a79e-0f663340a525" />

*Country selection*

<img width="2311" height="1343" alt="image" src="https://github.com/user-attachments/assets/735ebc59-652b-4ff6-a9a6-e6b69ebcaabf" />

*Game view*

<img width="2313" height="1336" alt="image" src="https://github.com/user-attachments/assets/208d0c47-675b-4d9e-9188-a27402b5574f" />

*Conquering in progress*



