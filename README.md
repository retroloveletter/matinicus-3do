# MATINICUS
## 3D sector-based FPS engine for 3DO by Erick Marquez

# General
Due to licensing, Terminus music, Thessaly Lerner's voice, and Terminus textures will not be included in this release.

I recommend that you run all bat files from a terminal so that you can see errors / result output. 

All game textures and sprites end up linked in single cel files:
texccbs.cel and spriteccbs.cel

All textures and sprites must have dimensions that are powers of two.

All textures are 4bpp.

Sprite bpp varies and are converted appropriately via sprite cel build script.


# Dev Environment Setup

## Python
You will need Python to run various engine tools.
The version used to create Terminus was 3.14.7
Your path also needs to be set so that the 'python' command is recognized.

## 3DO devkit
https://github.com/trapexit/3do-devkit
See 'Download and Install' in trapexit's README.

This project contains the bin, lib, and include versions used during Terminus development.
Note that I have my own folio which is not part of the devkit, located under lib/community/matinicus_folio.lib.

This folio is also referenced in the makefile. Don't forget about this lib if you update the devkit files.

# How to Launch
A sample ISO has been built and is located under /iso 

# How to Rebuild
make clean

make

result: updated ISO will be under /iso

# License
Please see LICENSE file.

If you create mods for Terminus, I ask that you not present them as products published or officially released / endorsed by me or any other person involved in Terminus. Please do not use any Terminus assets that are not already included in this release due to licensing.

# How to Modify Maps
Download and install Ultimate Doom Builder (UDB).

Add original DOOM.WAD as a WAD resource when opening Matinicus WAD files. 
I cannot distribute DOOM.WAD, you will have to obtain on your own.

All maps start out as WAD files and are later converted.

The Matinicus engine does not read WAD files.

Due to various 3DO constraints, WAD files are carefully curated. 

Open and review /assets/wads/Map0.wad and Map1.wad

Run make-maps.bat from a terminal to re-convert UDB maps to engine map format.

This script relies on having python installed, see 'Dev Environment Setup'.

## General UDB config:
Add DOOM.WAD as WAD resource.

Game configuration: Doom - Doom Format.

Ensure nodes are built upon saving WAD.

Custom textures are added using Slade3.

Texture names must be 4 characters wide at this time. Follow existing conventions.

DOOM entities are converted to custom engine entities.

# How to Modify Sprites
Update BMP files under assets/sprites
Run: make-sprites.bat

# How to Modify Textures
Update BMP files under assets/textures

Run: make-textures.bat

PNG files under the udb folder are for slade3. These are viewable within UDB.
Modifying the PNG files will not update the in-game graphics.

# How to Modify Skybox
Update BMP files under assets/skybox

Run: make-skybox.bat

# How to Modify HUD Graphics
Update BMP files under assets/hud

Run: make-hud.bat

# How to Update Title Screen / Credits screen
Update BMP files under assets/title

Run: make-title.bat

# Final Notes (for now)
I plan to release documentation to this repository over time and refactor / improve the code.

I recommend you launch matinicus.iso and view the two map files in Ultimate Doom Builder. This will give you an idea of how specials, triggers, and game object placement work in the engine.
