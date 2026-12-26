# The HDR picture (P0194)

For a display that is in HDR (Windows' Settings > Display > Use HDR), in all three renderers. Settings > Advanced > HDR
turns it on; it is off until then, and a change waits for the next start. **It has not been seen on an HDR display yet**: what is checked is
listed at the end, and how it looks has to be judged on one.

## Where the brightness comes from

The game already has it. The scene's targets hold `sqrt(light / 4)`, so light up to four times the display's white
survives until the last pass over the scene, which adds the bloom, squeezes everything past 0.75 in under 1 and grades
the result through the map's lookup table. With HDR that pass keeps the grading and gives back what the squeeze took:

    ordinary:  picture = grade(squeeze(c))
    HDR:       picture = grade(squeeze(c)) * c / squeeze(c)

Below 0.75 (`c = squeeze(c)`) the picture is the game's own. Nothing is invented above it: a sky or a lamp the artists
left under white stays under white.

## The frame

1. The scene is drawn into 16 bits a channel (`R16G16B16A16_UNORM`) where the game has 8, for steps too fine to see at HDR's
   brightness. The range and the blending are the game's.
2. The last pass writes the frame into a 16-bit floating point image that stands in for the back buffer (target 2).
   The passes after it, the HUD and the menus draw over it as they always did, white being 1.
3. Copies of the frame that later passes read go to an image of their own: the game uses one image for copies of the
   scene and of the frame, which now have different formats (`Hdr_ResolveDestination`).
4. Before presenting, one pass turns the frame into the display's signal: the square (the game's own brightness curve
   treats the frame as square roots), times white in nits, rolled off into the display's peak from four fifths of it
   with the colour kept, Rec. 2020, ST 2084 in ten bits, half a step of noise against banding.

The shaders are `tools/shaders/hdr.hlsl`. The game's two are recognised by the checksums in their containers as a zone
loads (`Hdr_PixelShader`) and replaced then, so no draw asks whether the picture is HDR; without HDR nothing changes.

## White and peak

- `r_hdrWhite`: how bright white is, in nits. 0 (Auto) is Windows' own "SDR content brightness", so the menus are as bright as
  other programs.
- `r_hdrPeak`: the brightest the display gets. 0 (Auto) is what the display tells Windows, 1000 if it gives nothing usable.
- The game's brightness setting works as in exclusive fullscreen; the display's gamma ramp is left alone.

## Presenting

HDR10 (`R10G10B10A2`, `RGB_FULL_G2084_NONE_P2020`). Direct3D 11 and 12 ask the swap chain for the colour space, Vulkan
looks for the surface format; if it can't be had, the picture is an ordinary one and the menu says so. In Direct3D 11 the HDR swap chain is flip
model in exclusive fullscreen too. HDR turned off in Windows while the game runs: Windows converts Direct3D's picture, and
the Vulkan renderer shows an ordinary one from its next swap chain.

Screenshots, theater's captures and the livestream get an ordinary picture, cut off at white.

## Checked

- `tests/enhanced/test_hdr.py`: the shaders against the game's arithmetic, and the signal decoded.
- A multiplayer match in each renderer on a machine without a graphics card or an HDR display, with the display check
  bypassed: the captured signal, decoded, is the ordinary picture with highlights up to 800 nits (white at 200).
  A change of resolution in Direct3D 12.

## Not done

- The thermal scope's own last pass, and Zombies' and the campaign's effects over the finished frame, may cut highlights off at white.
- The campaign: builds, not played with it.
- NVIDIA's TXAA doesn't go with it.
