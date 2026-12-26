// The enhanced build's own entries of the renderer's target table (store_renderTargets, 72 long). The game fills the
// first 59 and only its shutdown loop, which releases every entry, touches the rest.
#pragma once

// P0124 (B0205): the scene on 720 lines, what the bloom starts from. Empty when the scene has no more lines than that.
enum : unsigned char { BLOOM_SOURCE_TARGET = 71 };
enum { BLOOM_SOURCE_LINES = 720 };

// P0194: the HDR picture's frame, which stands in for the back buffer, and the image of its size that the passes after the
// bloom read the frame back from. Empty without HDR.
enum : unsigned char { HDR_FRAME_TARGET = 70, HDR_FRAME_COPY_TARGET = 69 };
