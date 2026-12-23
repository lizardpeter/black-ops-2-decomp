/* The game's two uses of JPEG (enhanced/gfx_d3d/jpeg_buffer.cpp, enhanced/webm/jpeg_picture.cpp) on libjpeg-turbo
   3.2.2. This repo's own. Nothing here reads or writes past what it was given: every error of the library, a picture
   that doesn't fit included, ends in setjmp's second return. */
#include <setjmp.h>
#include <stddef.h>
#include <string.h>
#include "jinclude.h"
#include "jpeglib.h"
#include "jerror.h"

typedef struct {
    struct jpeg_error_mgr library;  /* first: the library only knows this part */
    jmp_buf stop;
} Errors;

static void on_error(j_common_ptr jpeg)
{
    longjmp(((Errors *)jpeg->err)->stop, 1);
}

static void on_message(j_common_ptr jpeg, int level) {}
static void no_output(j_common_ptr jpeg) {}

static struct jpeg_error_mgr *errors(Errors *e)
{
    jpeg_std_error(&e->library);
    e->library.error_exit = on_error;
    e->library.emit_message = on_message;
    e->library.output_message = no_output;
    return &e->library;
}

static void nothing(j_compress_ptr jpeg) {}

static boolean full(j_compress_ptr jpeg)
{
    ERREXIT1(jpeg, JERR_BUFFER_SIZE, 0);
    return FALSE;
}

/* a picture of blue, green, red bytes as the game's own settings make it (libjpeg's defaults at a quality); the size, 0 when it can't be made */
unsigned t6_jpeg_encode(const unsigned char *bgr, unsigned width, unsigned height, int quality, const char *comment,
                        unsigned char *out, unsigned size)
{
    struct jpeg_compress_struct jpeg;
    struct jpeg_destination_mgr to = {out, size, nothing, full, nothing};
    Errors e;
    memset(&jpeg, 0, sizeof jpeg);
    jpeg.err = errors(&e);
    if (setjmp(e.stop)) {
        jpeg_destroy_compress(&jpeg);
        return 0;
    }
    jpeg_create_compress(&jpeg);
    jpeg.dest = &to;
    jpeg.image_width = width;
    jpeg.image_height = height;
    jpeg.input_components = 3;
    jpeg.in_color_space = JCS_EXT_BGR;
    jpeg_set_defaults(&jpeg);
    jpeg_set_quality(&jpeg, quality, TRUE);
    jpeg_start_compress(&jpeg, TRUE);
    if (comment && *comment)
        jpeg_write_marker(&jpeg, JPEG_COM, (const JOCTET *)comment, (unsigned)strlen(comment) + 1);
    while (jpeg.next_scanline < jpeg.image_height) {
        JSAMPROW row = (JSAMPROW)bgr + (size_t)jpeg.next_scanline * width * 3;
        jpeg_write_scanlines(&jpeg, &row, 1);
    }
    jpeg_finish_compress(&jpeg);
    jpeg_destroy_compress(&jpeg);
    return size - (unsigned)to.free_in_buffer;
}

static void too_many_scans(j_common_ptr jpeg)
{
    /* a small file can ask for the whole picture to be gone over thousands of times */
    if (((j_decompress_ptr)jpeg)->input_scan_number > 100)
        ERREXIT(jpeg, JERR_CANT_SUSPEND);
}

/* a picture's planes as they are stored, one after the other with no gaps: brightness, then the two of color at their
   own size (none for a gray picture). size[]: width, height, and the color planes'. 0 when it isn't a JPEG with one or
   three planes, the two color planes differ in size, or it doesn't fit. */
int t6_jpeg_planes(const unsigned char *data, unsigned length, unsigned char *out, unsigned room, int size[4])
{
    struct jpeg_decompress_struct jpeg;
    struct jpeg_progress_mgr progress = {too_many_scans};
    Errors e;
    memset(&jpeg, 0, sizeof jpeg);
    jpeg.err = errors(&e);
    if (setjmp(e.stop)) {
        jpeg_destroy_decompress(&jpeg);
        return 0;
    }
    jpeg_create_decompress(&jpeg);
    jpeg.progress = &progress;
    jpeg_mem_src(&jpeg, data, length);
    jpeg_read_header(&jpeg, TRUE);
    jpeg.raw_data_out = TRUE;
    jpeg.do_fancy_upsampling = FALSE;
    jpeg.out_color_space = jpeg.jpeg_color_space;
    if (jpeg.num_components != 1 && jpeg.num_components != 3 || jpeg.data_precision != 8)
        ERREXIT(&jpeg, JERR_CONVERSION_NOTIMPL);
    unsigned long long total = 0;
    int widths[3], heights[3], starts[3];
    jpeg_calc_output_dimensions(&jpeg);
    for (int i = 0; i < jpeg.num_components; i++) {
        const jpeg_component_info *c = &jpeg.comp_info[i];
        widths[i] = (int)(((unsigned long long)jpeg.image_width * c->h_samp_factor + jpeg.max_h_samp_factor - 1) / jpeg.max_h_samp_factor);
        heights[i] = (int)(((unsigned long long)jpeg.image_height * c->v_samp_factor + jpeg.max_v_samp_factor - 1) / jpeg.max_v_samp_factor);
        starts[i] = (int)total;
        total += (unsigned long long)widths[i] * heights[i];
        if (total > room)
            ERREXIT1(&jpeg, JERR_BUFFER_SIZE, 0);
    }
    if (jpeg.num_components == 3 && (widths[1] != widths[2] || heights[1] != heights[2] ||
                                     widths[0] != (int)jpeg.image_width || heights[0] != (int)jpeg.image_height))
        ERREXIT(&jpeg, JERR_CONVERSION_NOTIMPL);
    jpeg_start_decompress(&jpeg);
    /* the library writes whole blocks, so a row of them at a time goes through memory of its own */
    JSAMPARRAY blocks[3];
    for (int i = 0; i < jpeg.num_components; i++) {
        const jpeg_component_info *c = &jpeg.comp_info[i];
        blocks[i] = (*jpeg.mem->alloc_sarray)((j_common_ptr)&jpeg, JPOOL_IMAGE, c->width_in_blocks * DCTSIZE,
                                              c->v_samp_factor * DCTSIZE);
    }
    for (int done[3] = {0}; jpeg.output_scanline < jpeg.output_height;) {
        if (!jpeg_read_raw_data(&jpeg, blocks, jpeg.max_v_samp_factor * DCTSIZE))
            ERREXIT(&jpeg, JERR_CANT_SUSPEND);
        for (int i = 0; i < jpeg.num_components; i++)
            for (int y = 0; y < jpeg.comp_info[i].v_samp_factor * DCTSIZE && done[i] < heights[i]; y++, done[i]++)
                memcpy(out + starts[i] + (size_t)done[i] * widths[i], blocks[i][y], widths[i]);
    }
    size[0] = widths[0];
    size[1] = heights[0];
    size[2] = jpeg.num_components == 3 ? widths[1] : 0;
    size[3] = jpeg.num_components == 3 ? heights[1] : 0;
    jpeg_destroy_decompress(&jpeg);
    return 1;
}
