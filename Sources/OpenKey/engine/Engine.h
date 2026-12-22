//
//  Engine.h
//  OpenKey
//
//  Created by Tuyen on 1/18/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//

#ifndef Engine_h
#define Engine_h

#include <locale>
#include <codecvt>

#include "DataType.h"
#include "Vietnamese.h"
#include "Macro.h"
#include "SmartSwitchKey.h"
#include "ConvertTool.h"

#define IS_DEBUG 1

#ifndef LOBYTE
#define LOBYTE(data) (data & 0xFF)
#endif // !LOBYTE
#ifndef HIBYTE
#define HIBYTE(data) ((data>>8) & 0xFF)
#endif // !HIBYTE

#define GET_SWITCH_KEY(data) (data & 0xFF)
#define HAS_CONTROL(data) ((data & 0x100) ? 1 : 0)
#define HAS_OPTION(data) ((data & 0x200) ? 1 : 0)
#define HAS_COMMAND(data) ((data & 0x400) ? 1 : 0)
#define HAS_SHIFT(data) ((data & 0x800) ? 1 : 0)
#define GET_BOOL(data) (data ? 1 : 0)
#define HAS_BEEP(data) (data & 0x8000)
#define HOTKEY_DISABLED 0x1000	//hot key is turned off by user (keeps the keys to turn it on again)
#define IS_HOTKEY_ON(data) (((data) & HOTKEY_DISABLED) == 0)
#define SET_SWITCH_KEY(data, key) data = (data & 0xFF) | key
#define SET_CONTROL_KEY(data, val) data|=val<<8;
#define SET_OPTION_KEY(data, val) data|=val<<9;
#define SET_COMMAND_KEY(data, val) data|=val<<10;

//define these variable in your application
//API
/*
 * 0: English
 * 1: Vietnamese
 */
extern int vLanguage;

/*
 * 0: Telex
 * 1: VNI
 * 2: Simple Telex 1
 * 3: Simple Telex 2
 * 4: VIQR
 * 5: custom (vCustomInputKeys)
 */
extern int vInputType;

/*
 * Keys of the custom input type, one per action:
 * 0..4: marks (sắc, huyền, hỏi, ngã, nặng), 5: remove mark, 6: circumflex (â ê ô), 7: horn (ơ ư), 8: breve (ă),
 * 9: horn or breve (ă ơ ư, like Telex "w"), 10: đ, 11: â only, 12: ê only, 13: ô only.
 * Value: key code | CUSTOM_INPUT_SHIFT (symbols and digits typed with Shift), 0: none. Letters ignore Shift.
 * Defined in the engine (default: Telex keys).
 */
#define CUSTOM_INPUT_ACTION_COUNT 14
#define CUSTOM_INPUT_SHIFT 0x800
extern int vCustomInputKeys[CUSTOM_INPUT_ACTION_COUNT];
extern const int vCustomInputPresets[3][CUSTOM_INPUT_ACTION_COUNT]; //Telex, VNI, VIQR

/**
 * 0: No
 * 1: Yes
 */
extern int vFreeMark;

/**
 * Free mark position ("gõ dấu tự do")
 * 1: mark/tone keys can be typed anywhere in the word: "toio", "toans" (default)
 * 0: mark/tone keys must be typed right after the vowel they change: "tooi", "toasn"
 */
extern int vFreeMarkPosition;

/*
 * 0: Unicode
 * 1: TCVN3 (ABC)
 * 2: VNI-Windows
 */
extern int vCodeTable;

/*
 * first 8 bit: keycode
 * bit 8: Control on/off
 * bit 9: Option on/off
 * bit 10: Command on/off
 */
extern int vSwitchKeyStatus;

/**
 * 0: No
 * 1: Yes
 */
extern int vCheckSpelling;

/*
 * 0: òa, úy
 * 1: oà uý
*/
extern int vUseModernOrthography;

/**
 * 0: No
 * 1: Yes
 * (cc=ch, gg=gi, kk=kh, nn=ng, qq=qu, pp=ph, tt=th, uu=ươ)
 */
extern int vQuickTelex;

/**
 * Work together with vCheckSpelling
 * 0: No
 * 1: Yes
 *
 */
extern int vRestoreIfWrongSpelling;

/*
 * Fix recommend browser's address, excel,...
 * 0: No
 * 1: Yes
 */
extern int vFixRecommendBrowser;

/**
 * Macro on or off
 */
extern int vUseMacro;

/**
 * Still use macro if you are in english mode
 */
extern int vUseMacroInEnglishMode;

/**
 * Ex: define: btw -> by the way
 * Type: `Btw` -> `By the way`
 * Type: `BTW` -> `BY THE WAY`
 */
extern int vAutoCapsMacro;

/**
 * auto switch language when switch app
 * 0: No
 * 1: Yes
 */
extern int vUseSmartSwitchKey;

/**
 * Auto write upper case character for first letter.
 * 0: No
 * 1: Yes
 */
extern int vUpperCaseFirstChar;

/**
 * Temporarily turn off spell checking with Ctrl key
 * 0: No
 * 1: Yes
 */
extern int vTempOffSpelling;

/**
 * Allow write word with consonant Z, F, W, J
 * 0: No
 * 1: Yes
 */
extern int vAllowConsonantZFWJ;

/**
 * Ethnic minority names / place names (Krông Pắc, Chư Prông, M'Đrắk, Đạ Tẻh, Ea Tul...)
 * consonant clusters at the beginning (kr, pr, đr, kd...), end consonants "k", "h", "l", "r",
 * and initial "z w j f"
 * 0: No
 * 1: Yes
 */
extern int vMinorityNames;

/**
 * 0: No; 1: Yes
 * f -> ph: fanh -> phanh,...
 * j ->gi: jang -> giang,...
 * w ->qu: wen -> quen,...
 */
extern int vQuickStartConsonant;

/**
 * 0: No; 1: Yes
 * g -> ng: hag -> hang,...
 * h -> nh: vih -> vinh,...
 * k -> ch: bak -> bach,...
 */
extern int vQuickEndConsonant;

/**
 * 0: No; 1: Yes
 * Auto remember table code for each application
 */
extern int vRememberCode;

/**
 * 0: No; 1: Yes
 * Turn off Vietnamese when typing in another language.
 */
extern int vOtherLanguage;

/**
 * 0: No; 1: Yes
 * Temporarily turn off OpenKey  by hot key (Command on mac, Alt on Windows and Linux)
 */
extern int vTempOffOpenKey;

/**
 * Call this function first to receive data pointer
 */
void* vKeyInit();

/**
 * Convert engine character to real character
 */
Uint32 getCharacterCode(const Uint32& data);

/**
 * MAIN entry point for each key
 * event: mouse or keyboard event
 * state: additional state for event
 * data: key code
 * isCaps: caplock is on or shift key is pressing
 * otherControlKey: ctrl, option,... is pressing
 */
void vKeyHandleEvent(const vKeyEvent& event,
                     const vKeyEventState& state,
                     const Uint16& data,
                     const Uint8& capsStatus=0,
                     const bool& otherControlKey=false);

/**
 * Start a new word
 */
void startNewSession();

/**
 * Start a new word and forget the words typed before it: the text before the cursor is not known any more
 */
void vResetTyping();

/**
 * do some task in english mode (use for macro)
 */
void vEnglishMode(const vKeyEventState& state, const Uint16& data, const bool& isCaps, const bool& otherControlKey);

/**
 * temporarily turn off spell checking
 */
void vTempOffSpellChecking();

/**
 * reset spelling value
 */
void vSetCheckSpelling();

/**
 * temporarily turn off OpenKey engine
 */
void vTempOffEngine(const bool& off=true);

/**
 * Restore the current word to the keys typed ("việt" -> "vieejt"), for the "restore word" hot key.
 * Returns true if the word changed: the result is in the hook state (vWillProcess).
 */
bool vRestoreWord();

/**
 * The cursor was moved right after an existing word: load this word (Unicode text that is already on screen,
 * oldest character first) as the current word, so next keys can change it ("văn" + "4" -> "vẵn").
 * Only works with the Unicode code table and when no word is being typed.
 * Return false (nothing changed) if the text is not a word made of Vietnamese / Latin letters.
 */
bool vLoadWordBeforeCursor(const wchar_t* text, const int& length);

/**
 * some utils function
 */
wstring utf8ToWideString(const string& str);
string wideStringToUtf8(const wstring& str);

#endif /* Engine_h */
