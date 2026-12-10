// The PC camera of the Store build (WebM/WebM_camera_pc.cpp): a DirectShow capture graph wrapped in a class
// VideoCapture (RTTI .?AVCallbackHandler@VideoCapture@@ names its nested sample grabber callback). No PDB has the
// type; the layout is from the code and the member names are made up.
#pragma once

struct VideoCaptureDevice {          // 0x18 bytes, an array made with new[] (its count before it)
    char *name;
    wchar_t *friendlyName;           // the filter's name in the graph
    void *filter;                    // IBaseFilter
};

struct VideoCapture {
    void *graph;                     // 00 IGraphBuilder
    void *captureBuilder;            // 08 ICaptureGraphBuilder2
    void *control;                   // 10 IMediaControl
    void *nullRenderer;              // 18 IBaseFilter
    void *grabberFilter;             // 20 IBaseFilter: the sample grabber
    void *grabber;                   // 28 ISampleGrabber
    bool running;                    // 30
    unsigned char pad31[7];
    VideoCaptureDevice *devices;     // 38
    VideoCaptureDevice *current;     // 40: the device wired into the graph
    int deviceCount;                 // 48
    unsigned int pad4C;
    void *handler;                   // 50 VideoCapture::CallbackHandler (0x18 bytes)
};
static_assert(sizeof(VideoCaptureDevice)==0x18,"Store VideoCaptureDevice");
static_assert(__builtin_offsetof(VideoCapture,running)==0x30 && __builtin_offsetof(VideoCapture,devices)==0x38
    && __builtin_offsetof(VideoCapture,deviceCount)==0x48 && __builtin_offsetof(VideoCapture,handler)==0x50
    && sizeof(VideoCapture)==0x58,"Store VideoCapture");

extern VideoCapture *webm_cameraPC;     // 1441FC9E8 (names made up)
extern unsigned char *webm_cameraPixels;  // 1441FC9F0: the last frame, 24-bit BGR, bottom row first
