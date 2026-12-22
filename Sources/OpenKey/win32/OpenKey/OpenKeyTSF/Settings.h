//
// Settings.h
// Engine settings of the TSF text service (read from OpenKey's registry values)
//

#pragma once
#include <windows.h>

extern int tsfEditAtCursor; //vEditAtCursor: edit the word before the cursor

void tsfLoadSettings();
