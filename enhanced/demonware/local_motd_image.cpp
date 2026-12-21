// enhanced/demonware/local_motd_image.cpp: the image the local service's message of the day shows, made here as a
// PNG rather than kept as a file.
//
// The Store client's MOTD (ui_mp/t6/menus/motd.lua) shows its "image" once the image descriptors are in: it looks
// the name up among them (Engine.GetMOTDImageFileID, 1406C9EE0: the bdFileMetaData listAllPublisherFiles returned,
// by file name) and runs "addThumbnail <type> <file ID> 1", whose download (preDownloadPublisherFile, then the file
// over HTTP into a 128 KB buffer) the thumbnail viewer decodes with libpng. It reads the rows as 8-bit RGBA without
// asking libpng to convert them (an RGB file came out sheared), and draws the image into a square, so the image is
// 256 x 256 RGBA, deflated (256 KB raw would not fit the buffer).
//
// The picture: a wireframe globe in the menus' orange over a dark vertical gradient, with the local service as a
// node at its middle. Every row of the background is one colour and the shapes are flat, so after PNG's Sub filter
// most of the image is runs of zeros, which the encoder below (fixed Huffman codes, runs as distance-1 matches)
// keeps small.
#if defined(T6_STORE) || defined(T6_HOST_TEST)
#include "enhanced/local_service.h"
#include "enhanced/local_service_core.h"

#include <string.h>

namespace LocalService
{
using core::Out;
namespace
{
constexpr unsigned side = 256, rowBytes = 1 + side * 4;

float Sqrt(float x) { return x > 0 ? __builtin_sqrtf(x) : 0; }
float Abs(float x) { return x < 0 ? -x : x; }
float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

// a stroke's coverage of a pixel from its distance to the stroke's middle line (one pixel of antialiasing)
float Stroke(float distance, float width) { return Clamp01(width * 0.5f + 0.5f - Abs(distance)); }

struct Colour
{
	float r, g, b;
};

void Blend(Colour &c, const Colour &over, float alpha)
{
	c.r += (over.r - c.r) * alpha;
	c.g += (over.g - c.g) * alpha;
	c.b += (over.b - c.b) * alpha;
}

u8 Byte(float v) { return u8(Clamp01(v / 255.0f) * 255.0f + 0.5f); }

// one pixel of the picture
void Pixel(unsigned px, unsigned py, u8 out[4])
{
	const float t = float(py) / float(side - 1);
	Colour c{28 - 16 * t, 30 - 17 * t, 34 - 19 * t};  // the background, one colour a row
	const Colour orange{244, 122, 32}, dim{150, 76, 24}, white{250, 246, 238};
	const float cx = 128, cy = 128, radius = 92;
	const float x = float(px) + 0.5f - cx, y = float(py) + 0.5f - cy;
	const float d = Sqrt(x * x + y * y);
	if (d < radius + 2)
	{
		// inside the globe: the meridians (ellipses through the poles) and parallels (chords), dimmer than the rim
		float lines = 0;
		const float widths[] = {0.34f, 0.71f};
		for (float k : widths)
		{
			const float rx = radius * k;
			// the distance to the ellipse (x/rx)^2 + (y/radius)^2 = 1, to first order
			const float f = x * x / (rx * rx) + y * y / (radius * radius) - 1;
			const float gx = 2 * x / (rx * rx), gy = 2 * y / (radius * radius);
			const float g = Sqrt(gx * gx + gy * gy);
			if (g > 0)
				lines += Stroke(f / g, 2.0f);
		}
		lines += Stroke(x, 2.0f);  // the middle meridian
		const float parallels[] = {-0.62f, -0.31f, 0, 0.31f, 0.62f};
		for (float p : parallels)
			lines += Stroke(y - p * radius, 2.0f);
		Blend(c, dim, Clamp01(lines) * Clamp01(radius - 1 - d));
	}
	Blend(c, orange, Stroke(d - radius, 4.0f));  // the rim
	Blend(c, orange, Stroke(d - (radius + 14), 2.0f) * 0.55f);  // a ring around it
	Blend(c, orange, Clamp01(20.5f - d) * 0.35f);  // the node's glow
	Blend(c, white, Clamp01(12.5f - d));  // the node
	out[0] = Byte(c.r);
	out[1] = Byte(c.g);
	out[2] = Byte(c.b);
	out[3] = 255;
}

// A bit writer for deflate (bits from the low end of each byte)
struct Bits
{
	Out &out;
	unsigned buffer = 0, count = 0;
	void Put(unsigned value, unsigned n)
	{
		buffer |= value << count;
		count += n;
		while (count >= 8)
		{
			out.Byte(u8(buffer));
			buffer >>= 8;
			count -= 8;
		}
	}
	// a Huffman code, which deflate writes from its top bit
	void Code(unsigned code, unsigned n)
	{
		unsigned reversed = 0;
		for (unsigned i = 0; i < n; ++i)
			reversed |= ((code >> i) & 1) << (n - 1 - i);
		Put(reversed, n);
	}
	void Flush()
	{
		if (count)
			out.Byte(u8(buffer));
		buffer = count = 0;
	}
};

// a literal or length symbol in the fixed Huffman code
void Symbol(Bits &bits, unsigned s)
{
	if (s < 144)
		bits.Code(0x30 + s, 8);
	else if (s < 256)
		bits.Code(0x190 + s - 144, 9);
	else if (s < 280)
		bits.Code(s - 256, 7);
	else
		bits.Code(0xC0 + s - 280, 8);
}

// a match of length 3..258 at distance 1
void Run(Bits &bits, unsigned length)
{
	static const unsigned short base[] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
	                                      31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
	static const u8 extra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
	unsigned i = 28;
	while (base[i] > length)
		--i;
	Symbol(bits, 257 + i);
	bits.Put(length - base[i], extra[i]);
	bits.Code(0, 5);  // distance code 0: distance 1
}

// a zlib stream of data: one fixed-Huffman block, runs of a repeated byte as matches
void Deflate(Out &out, const u8 *data, unsigned n)
{
	out.Byte(0x78);
	out.Byte(0x01);
	Bits bits{out};
	bits.Put(1, 1);  // the final block
	bits.Put(1, 2);  // fixed Huffman codes
	for (unsigned i = 0; i < n;)
	{
		Symbol(bits, data[i]);
		unsigned run = 0;
		while (i + 1 + run < n && run < 258 && data[i + 1 + run] == data[i])
			++run;
		++i;
		if (run >= 3)
		{
			Run(bits, run);
			i += run;
		}
	}
	Symbol(bits, 256);  // the end of the block
	bits.Flush();
	unsigned a = 1, b = 0;
	for (unsigned i = 0; i < n; ++i)
	{
		a = (a + data[i]) % 65521;
		b = (b + a) % 65521;
	}
	out.U32BE(b << 16 | a);
}

unsigned Crc32(const u8 *data, unsigned n)
{
	unsigned crc = ~0u;
	for (unsigned i = 0; i < n; ++i)
	{
		crc ^= data[i];
		for (int k = 0; k < 8; ++k)
			crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

// a PNG chunk: its length, type and data (written by fill after the type), and the CRC of the type and data
template<class Fill>
void Chunk(Out &out, const char type[4], Fill fill)
{
	const unsigned start = out.size;
	out.U32BE(0);
	out.Bytes(reinterpret_cast<const u8 *>(type), 4);
	fill();
	if (!out.ok)
		return;
	const unsigned length = out.size - start - 8;
	Out size{out.data + start, 0, 4};
	size.U32BE(length);
	out.U32BE(Crc32(out.data + start + 4, length + 4));
}
}  // namespace

unsigned MotdImage(u8 *buffer, unsigned capacity)
{
	u8 *rows = static_cast<u8 *>(Allocate(side * rowBytes));
	if (!rows)
		return 0;
	// each row Sub-filtered: its filter type, then each byte less the one a pixel to its left
	for (unsigned y = 0; y < side; ++y)
	{
		u8 *row = rows + y * rowBytes;
		row[0] = 1;
		u8 previous[4] = {};
		for (unsigned x = 0; x < side; ++x)
		{
			u8 pixel[4];
			Pixel(x, y, pixel);
			for (unsigned k = 0; k < 4; ++k)
			{
				row[1 + x * 4 + k] = u8(pixel[k] - previous[k]);
				previous[k] = pixel[k];
			}
		}
	}
	Out out{buffer, 0, capacity};
	static const u8 signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	out.Bytes(signature, sizeof(signature));
	Chunk(out, "IHDR", [&] {
		out.U32BE(side);
		out.U32BE(side);
		out.Byte(8);  // bits a channel
		out.Byte(6);  // RGBA
		out.Byte(0);  // deflate
		out.Byte(0);  // the adaptive filters
		out.Byte(0);  // not interlaced
	});
	Chunk(out, "IDAT", [&] { Deflate(out, rows, side * rowBytes); });
	Chunk(out, "IEND", [] {});
	Free(rows);
	return out.ok ? out.size : 0;
}
}  // namespace LocalService
#endif
