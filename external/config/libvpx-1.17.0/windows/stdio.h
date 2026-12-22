/* the freestanding build's, and what libvpx needs besides */
#pragma once
#include_next <stdio.h>
#define EOF (-1)
#define vsnprintf _vsnprintf  /* its one caller ends the text itself */
