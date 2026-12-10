// VC100 (VS2010) <ctype.h>, as far as the reconstruction needs it.
//
// Build environment, not game source. tolower and isalnum are real functions in the original (_tolower, _isalnum),
// called with a char sign-extended to int, as here.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

int tolower(int c);
int isalnum(int c);

#ifdef __cplusplus
}
#endif
