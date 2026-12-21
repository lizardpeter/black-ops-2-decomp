"""The open-source libraries linked into the Store exe: the pinned upstream revision of each, what is copied into
external/, and how it is compiled for the check build; and the current releases the enhanced build uses instead
(ENHANCED). docs/external-libraries.md has the evidence for each version."""

FLAC = ["-DFLAC__NO_DLL", '-DVERSION="1.2.0"', "-DFLAC__CPU_X86_64", "-DHAVE_STDINT_H", "-Dinline=__inline",
        "-DSIZE_T_MAX=18446744073709551615ULL"]

# files: git pathspecs of the upstream tree that are copied (":!x" excludes)
# units: globs of the sources the check build compiles; skip: the ones among them the exe can't contain
# configure: built with upstream's configure and make instead
# compiled = False: the source needs headers that are not public (the reason is in the note)
LIBRARIES = [
    dict(name="libvpx", version="1.1.0", dir="libvpx-1.1.0", license="BSD-3-Clause (libvpx), ISC (nestegg)",
         url="https://github.com/webmproject/libvpx", commit="297dc90255cf9511bea26c1056aa5e118dae9028",
         files=["AUTHORS", "CHANGELOG", "LICENSE", "PATENTS", "README", "configure", "build/make", "*.mk", "vp8", "vpx",
                "vpx_mem", "vpx_ports", "vpx_scale", "libmkv", "nestegg/AUTHORS", "nestegg/LICENSE", "nestegg/README",
                "nestegg/halloc", "nestegg/include", "nestegg/src", "third_party/libyuv"],
         configure=True, note="VP8 encoder and decoder (the game's WebM code); built by upstream's own configure and make"),
    dict(name="libpng", version="1.5.12", dir="libpng-1.5.12", license="libpng",
         url="https://github.com/pnggroup/libpng", commit="795b564635c57ac443ebe8eaeff358dc86a76371",
         files=["LICENSE", "README", "CHANGES", "png*.c", "png*.h", ":!pngtest.c", "scripts/pnglibconf.h.prebuilt"],
         units=["png*.c"], includes=["config/libpng", "zlib-1.2.3"], flags=[], note=""),
    dict(name="zlib", version="1.2.3", dir="zlib-1.2.3", license="Zlib",
         url="https://github.com/madler/zlib", commit="abf180a067223611620dd97dd5681df7c7fa7c9b",
         files=["README", "ChangeLog", "FAQ", "*.c", "*.h", "contrib/minizip", ":!example.c", ":!minigzip.c",
                ":!contrib/*/*.c.orig"],
         units=["*.c"], skip=["gzio.c"], includes=[], flags=[],
         note="the game keeps its own edited copy (zlib/*.cpp in the server PDB, with an unzip.cpp based on minizip)"),
    dict(name="libjpeg", version="6b", dir="libjpeg-6b", license="IJG",
         url="https://github.com/libjpeg-turbo/ijg", commit="5ead57a34a398aa798f35bd7a6abad19b2e453e2",
         files=["README", "change.log", "jc*.c", "jd*.c", "je*.c", "jf*.c", "ji*.c", "jq*.c", "ju*.c", "jmemmgr.c",
                "jmemnobs.c", "jmemansi.c", "j*.h", "jconfig.vc", "filelist.doc", "structure.doc", "libjpeg.doc",
                ":!jpegtran.c"],
         units=["j*.c"], skip=["jmemansi.c"], includes=["config/libjpeg"], flags=[], note=""),
    dict(name="speex", version="1.1.9", dir="speex-1.1.9", license="BSD-3-Clause",
         url="https://github.com/xiph/speex", commit="8fdd7e5c15a1fae86753b967e93a7ebd239ed0b5",
         files=["AUTHORS", "COPYING", "ChangeLog", "README", "README.win32", "include", "libspeex", "win32/config.h",
                "win32/libspeex", ":!libspeex/test*.c"],
         units=["libspeex/*.c"], skip=["libspeex/modes_noglobals.c", "libspeex/mdf.c", "libspeex/jitter.c", "libspeex/medfilter.c"],
         includes=["speex-1.1.9/include", "speex-1.1.9/win32"], flags=["-DHAVE_CONFIG_H"], note="voice chat"),
    dict(name="flac", version="1.2.1", dir="flac-1.2.1", license="BSD-3-Clause; include/share/alloc.h LGPL-2.1+",
         url="https://github.com/xiph/flac", commit="ad6ede9d675aae9971fcde09ceb510f96138716b",
         files=["AUTHORS", "COPYING.LGPL", "COPYING.Xiph", "README", "include/FLAC", "include/share/alloc.h",
                "src/libFLAC", ":!src/libFLAC/ppc"],
         units=["src/libFLAC/*.c"], skip=["src/libFLAC/ogg_*.c", "src/libFLAC/metadata_iterators.c"],
         includes=["flac-1.2.1/include", "flac-1.2.1/src/libFLAC/include"], flags=FLAC,
         note="music decoding. Upstream's 1.2.1 Visual Studio project still defines VERSION as 1.2.0; the exe has that string"),
    dict(name="libtomcrypt", version="1.17", dir="libtomcrypt-1.17", license="public domain",
         url="https://github.com/libtom/libtomcrypt", commit="bbc52b9e1bf4b22ac4616e667b06d217c6ab004e",
         files=["LICENSE", "README", "changes", "src"],
         units=["src/**/*.c"], skip=["src/ciphers/aes/aes_tab.c", "src/ciphers/twofish/twofish_tab.c",
                                     "src/ciphers/safer/safer_tab.c", "src/hashes/sha2/sha224.c",
                                     "src/hashes/sha2/sha384.c", "src/hashes/whirl/whirltab.c", "src/prngs/sober128tab.c"],
         includes=["libtomcrypt-1.17/src/headers", "libtommath-0.41"],
         flags=["-DLTC_SOURCE", "-DLTM_DESC", "-DLTC_NO_ASM", "-DUSE_LTM"], note="used by DemonWare's bdCrypto"),
    dict(name="libtommath", version="0.41", dir="libtommath-0.41", license="public domain",
         url="https://github.com/libtom/libtommath", commit="333aebc89409194a49d8c47628ed70bdfabfb648",
         files=["LICENSE", "changes.txt", "bn*.c", "*.h"], units=["bn*.c"], includes=[], flags=[],
         note="big integers for LibTomCrypt"),
    dict(name="libHttpClient", version="e169f59 (2024-03-05)", dir="libHttpClient", license="MIT",
         url="https://github.com/microsoft/libHttpClient", commit="e169f59ef655028167e6100f4be3a0b2f115cc85",
         files=["LICENSE.md", "NOTICE.txt", "README.md", "Include", "Source"], compiled=False,
         note="linked from Microsoft's GDK library. Needs the GDK's headers to compile"),
    dict(name="xbox-live-api", version="8744d20 (GDK 2406)", dir="xbox-live-api", license="MIT",
         url="https://github.com/microsoft/xbox-live-api", commit="8744d20a7545c57b4524e2aaee3a270ec49f9570",
         files=["LICENSE.md", "README.md", "Include", "Source"], compiled=False,
         note="nearest public revision: the exe has build 2024.03.20240404.1, which was never published. Needs the GDK's "
              "headers and XAL, which is not open source, to compile"),
    dict(name="rapidjson", version="bc90fbc (2023-08-02)", dir="rapidjson", license="MIT",
         url="https://github.com/jasonsandlin/rapidjson", commit="bc90fbc12e6ec4054571c9e5e2fd1c38588ffd49",
         files=["license.txt", "readme.md", "include"], compiled=False,
         note="header only; xbox-live-api's submodule at that revision"),
]

# Current releases, linked into the enhanced Store DLLs by tools/build_recon.py --enhanced (docs/external-libraries.md).
# units are compiled as C with flags. Their globals are private to the DLL (never matched to the exe's by name).
ENHANCED = [
    dict(name="zlib (enhanced)", version="1.4", dir="zlib-1.4", license="Zlib",
         url="https://github.com/madler/zlib", commit="99623ef7097352da7993ba614161fd6a311e046e",
         files=["LICENSE", "README", "ChangeLog", "*.c", "*.h"],
         units=["adler32.c", "crc32.c", "inffast.c", "inflate.c", "inftrees.c", "zutil.c"], includes=["zlib-1.4"],
         flags=["-DZ_PREFIX", "-DNO_GZIP", "-DZ_SOLO"],
         note="replaces the game's inflate (enhanced/zlib/inflate.cpp)"),
    dict(name="libpng (enhanced)", version="1.6.59", dir="libpng-1.6.59", license="libpng-2.0",
         url="https://github.com/pnggroup/libpng", commit="cd952f49f95bb27154ae77dbb103032d95f6e580",
         files=["LICENSE", "README", "CHANGES", "png*.c", "png*.h", ":!pngtest.c"],
         units=["png.c", "pngerror.c", "pngget.c", "pngmem.c", "pngread.c", "pngrio.c", "pngrtran.c", "pngrutil.c",
                "pngset.c", "pngtrans.c"],
         includes=["config/libpng-1.6.59", "libpng-1.6.59", "zlib-1.4"], flags=["-DZ_PREFIX", "-DZ_SOLO"],
         note="replaces the thumbnail reader's libpng (enhanced/ui/ui_png_reader.cpp); reading only, "
              "config/libpng-1.6.59/t6.dfa"),
]
