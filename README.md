# Blue Bloom Fix

A Stormworks mod that boosts blue channel bloom in the game's bloom filter shader.

## What it does

Stormworks' bloom shader underweights the blue channel, causing blue light sources
and blue-coloured objects to appear flat and unlit compared to red and green.

This mod replaces `bloom_filter.glslf` with a corrected version that gives blue
a proper bloom boost — making blue lights, flames, and emissives look the way
they should.

## Multiplayer

Fully multiplayer friendly. The shader swap is **local only** — it only affects
your own game client. Other players are not affected and the game state is not
changed in any way. No desyncs, no conflicts.

## Installation

1. Click install on this mod page in the community mods tab.

**OR**

1. Open the SWML window
2. Click **Add mod...**
3. Select `bluebloomfix.zip`
4. Enable the mod in the list

## Toggling

Use the **Settings** tab in the SWML window to enable or disable the shader swap.
The change takes effect the next time the game starts.

## Compatibility

- Windows (native)
- Linux (via Steam/Proton)

## Uninstalling

Disable the mod in SWML **before** removing it — this automatically restores your
original vanilla shader. If you remove it while still enabled, manually rename:

```
Vanillabloom_filter.glslf  →  bloom_filter.glslf
```

Located in:
```
<Steam>/steamapps/common/Stormworks/rom/graphics/shaders/
```

## Author

KettleShot

## Sidenotes
1. I dislike git, however this is because im new to programming in general.
2. if you find any bugs I can be found in the SWML discord server.