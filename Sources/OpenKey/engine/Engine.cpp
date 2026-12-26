//
//  Engine.cpp
//  OpenKey
//
//  Created by Tuyen on 1/18/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//
#include <iostream>
#include <algorithm>
#include "Engine.h"
#include <string.h>
#include <list>
#include "Macro.h"

static vector<Uint8> _charKeyCode = {
    KEY_BACKQUOTE, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0, KEY_MINUS, KEY_EQUALS,
    KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET, KEY_BACK_SLASH,
    KEY_SEMICOLON, KEY_QUOTE, KEY_COMMA, KEY_DOT, KEY_SLASH
};

static vector<Uint8> _breakCode = {
    KEY_ESC, KEY_TAB, KEY_ENTER, KEY_RETURN, KEY_LEFT, KEY_RIGHT, KEY_DOWN, KEY_UP, KEY_COMMA, KEY_DOT,
    KEY_SLASH, KEY_SEMICOLON, KEY_QUOTE, KEY_BACK_SLASH, KEY_MINUS, KEY_EQUALS, KEY_BACKQUOTE, KEY_TAB
#if _WIN32
	, VK_INSERT, VK_HOME, VK_END, VK_DELETE, VK_PRIOR, VK_NEXT, VK_SNAPSHOT, VK_PRINT, VK_SELECT, VK_HELP,
	VK_EXECUTE, VK_NUMLOCK, VK_SCROLL
#endif
};

static vector<Uint8> _macroBreakCode = {
    KEY_RETURN, KEY_COMMA, KEY_DOT, KEY_SLASH, KEY_SEMICOLON, KEY_QUOTE, KEY_BACK_SLASH, KEY_MINUS, KEY_EQUALS
};

static Uint16 ProcessingChar[][11] = {
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D, KEY_Z}, //Telex
    {KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0}, //VNI
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D, KEY_Z}, //Simple Telex 1
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D, KEY_Z}, //Simple Telex 2
    {KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0}, //VIQR (handled as VNI)
    {KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_6, KEY_7, KEY_8, KEY_9, KEY_0}  //custom (handled as VNI)
};

/*----------------------------------------------------------------------------------------------------------
 VIQR and custom input types: each key with an action is translated to the VNI key of this action
 (1..5 marks, 6 circumflex, 7 horn, 8 breve, 9 đ, 0 remove mark) and the engine works as VNI.
 Digits typed as normal characters get LITERAL_DIGIT_FLAG (not VNI keys). Keys the engine gives back
 (restore, key that can't be applied) are translated back to the typed keys.
 ----------------------------------------------------------------------------------------------------------*/
#define LITERAL_DIGIT_FLAG 0x200
int vCustomInputKeys[CUSTOM_INPUT_ACTION_COUNT] = {
    KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_Z, 0, 0, 0, KEY_W, KEY_D, KEY_A, KEY_E, KEY_O
};
const int vCustomInputPresets[3][CUSTOM_INPUT_ACTION_COUNT] = {
    { KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_Z, 0, 0, 0, KEY_W, KEY_D, KEY_A, KEY_E, KEY_O }, //Telex
    { KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_0, KEY_6, KEY_7, KEY_8, 0, KEY_9, 0, 0, 0 }, //VNI
    { KEY_QUOTE, KEY_BACKQUOTE, KEY_SLASH | CUSTOM_INPUT_SHIFT, KEY_BACKQUOTE | CUSTOM_INPUT_SHIFT, KEY_DOT, 0,
      KEY_6 | CUSTOM_INPUT_SHIFT, KEY_EQUALS | CUSTOM_INPUT_SHIFT, KEY_9 | CUSTOM_INPUT_SHIFT, 0, KEY_D, 0, 0, 0 }, //VIQR
};
static const Uint16 _actionVniKey[CUSTOM_INPUT_ACTION_COUNT] = {
    KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_0, KEY_6, KEY_7, KEY_8, KEY_7, KEY_9, KEY_6, KEY_6, KEY_6
};
static int _vniKeyOrigin[10] = { 0 }; //typed key (| CUSTOM_INPUT_SHIFT) of the last translated VNI key 0..9
static bool _translatingInput = false;

static inline bool isTranslatedInputType(const int& type) {
    return type == vVIQR || type == vCustomInput;
}

#define IS_KEY_Z(key) (ProcessingChar[vInputType][10] == key)
#define IS_KEY_D(key) (ProcessingChar[vInputType][9] == key)
#define IS_KEY_W(key) ((vInputType != vVNI) ? ProcessingChar[vInputType][8] == key : \
                                    (vInputType == vVNI ? (ProcessingChar[vInputType][8] == key || ProcessingChar[vInputType][7] == key) : false))
#define IS_KEY_DOUBLE(key) ((vInputType != vVNI) ? (ProcessingChar[vInputType][5] == key || ProcessingChar[vInputType][6] == key || ProcessingChar[vInputType][7] == key) :\
                                        (vInputType == vVNI ? ProcessingChar[vInputType][6] == key : false))
#define IS_KEY_S(key) (ProcessingChar[vInputType][0] == key)
#define IS_KEY_F(key) (ProcessingChar[vInputType][1] == key)
#define IS_KEY_R(key) (ProcessingChar[vInputType][2] == key)
#define IS_KEY_X(key) (ProcessingChar[vInputType][3] == key)
#define IS_KEY_J(key) (ProcessingChar[vInputType][4] == key)

#define IS_MARK_KEY(keyCode) (((vInputType != vVNI) && (keyCode == KEY_S || keyCode == KEY_F || keyCode == KEY_R || keyCode == KEY_J || keyCode == KEY_X)) || \
                                        (vInputType == vVNI && (keyCode == KEY_1 || keyCode == KEY_2 || keyCode == KEY_3 || keyCode == KEY_5 || keyCode == KEY_4)))
#define IS_BRACKET_KEY(key) (key == KEY_LEFT_BRACKET || key == KEY_RIGHT_BRACKET)

#define VSI vowelStartIndex
#define VEI vowelEndIndex
#define VWSM vowelWillSetMark
#define hBPC HookState.backspaceCount
#define hNCC HookState.newCharCount
#define hCode HookState.code
#define hExt HookState.extCode
#define hData HookState.charData
#define GET getCharacterCode
#define hMacroKey HookState.macroKey
#define hMacroData HookState.macroData

//Data to sendback to main program
vKeyHookState HookState;

//private data
/**
 * data structure of each element in TypingWord (Uint64)
 * first 2 byte is character code or key code.
 * bit 16: has caps or not
 * bit 17: has tone ^ or not
 * bit 18: has tone w or not
 * bit 19 - > 23: has mark or not (Sắc, huyền, hỏi, ngã, nặng)
 * bit 24: is standalone key? (w, [, ])
 * bit 25: is character code or keyboard code; 1: character code; 0: keycode
 */
static Uint32 TypingWord[MAX_BUFF];
static Byte _index = 0;
static vector<Uint32> _longWordHelper; //save the word when _index >= MAX_BUFF
static list<vector<Uint32>> _typingStates; //Aug 28th, 2019: typing helper, save long state of Typing word, can go back and modify the word
vector<Uint32> _typingStatesData;

/**
 * Use for restore key if invalid word
 */
static Uint32 KeyStates[MAX_BUFF];
static Byte _stateIndex = 0;

static bool tempDisableKey = false;
//word length when a double mark key restored the word ("a33" -> "a3") and disabled the next marks.
//Deleting back before it enables marks again (needed when spell checking is off: nothing else resets it)
static int _tempDisableIndex = -1;
static int capsElem;
static int key;
static int markElem;
static bool isCorect = false;
static bool isChanged = false;
static Byte vowelCount = 0;
static Byte vowelStartIndex = 0;
static Byte vowelEndIndex = 0;
static Byte vowelWillSetMark = 0;
static int i, ii, iii;
static int j;
static int k, kk;
static int l;
static bool isRestoredW;
static Uint16 keyForAEO;
static bool isCheckedGrammar;
static bool _isCaps = false;
static int _spaceCount = 0; //add: July 30th, 2019
static bool _hasHandledMacro = false; //for macro flag August 9th, 2019
static Byte _upperCaseStatus = 0; //for Write upper case for the first letter; 2: will upper case
static bool _isCharKeyCode;
static vector<Uint32> _specialChar;
static bool _useSpellCheckingBefore;
static bool _hasHandleQuickConsonant;
static bool _willTempOffEngine = false;

//function prototype
void findAndCalculateVowel(const bool& forGrammar=false);
void insertMark(const Uint32& markMask, const bool& canModifyFlag=true);

static std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
wstring utf8ToWideString(const string& str) {
    return converter.from_bytes(str.c_str());
}

string wideStringToUtf8(const wstring& str) {
    return converter.to_bytes(str.c_str());
}

void* vKeyInit() {
    _index = 0;
    _stateIndex = 0;
    _useSpellCheckingBefore = vCheckSpelling;
    _typingStatesData.clear();
    _typingStates.clear();
    _longWordHelper.clear();
    return &HookState;
}

bool isWordBreak(const vKeyEvent& event, const vKeyEventState& state, const Uint16& data) {
    if (event == vKeyEvent::Mouse)
        return true;
    for (i = 0; i < _breakCode.size(); i++) {
        if (_breakCode[i] == data) {
            return true;
        }
    }
    return false;
}

bool isMacroBreakCode(const int& data) {
    for (i = 0; i < _macroBreakCode.size(); i++) {
        if (_macroBreakCode[i] == data) {
            return true;
        }
    }
    return false;
}

void setKeyData(const Byte& index, const Uint16& keyCode, const bool& isCaps) {
    if (index < 0 || index >= MAX_BUFF)
        return;
    TypingWord[index] = keyCode | (isCaps ? CAPS_MASK : 0);
}

bool _spellingOK = false;
bool _spellingFlag = false;
bool _spellingVowelOK = false;
Byte _spellingEndIndex = 0;

//quick end consonant "k" -> "ch", "h" -> "nh" only where "ch" / "nh" can be used: after "a", "e", "ê", "i", "y"
//("ăk" stays "ăk": Đắk Lắk; "ơk", "ôk", "uk", "ưh"... too: ethnic minority names)
static bool canQuickEndToCHNH(const Uint32& vowelData) {
    Uint16 vowel = vowelData & CHAR_MASK;
    if (vowel == KEY_A)
        return !(vowelData & (TONE_MASK | TONEW_MASK));
    return vowel == KEY_E || vowel == KEY_I || vowel == KEY_Y;
}

void checkSpelling(const bool& forceCheckVowel=false) {
    _spellingOK = false;
    _spellingVowelOK = true;
    _spellingEndIndex = _index;
    
    if (_index > 0 && CHR(_index-1) == KEY_RIGHT_BRACKET) {
        _spellingEndIndex = _index-1;
    }
    
    if (_spellingEndIndex > 0) {
        j = 0;
        //ethnic minority names: consonant clusters (Krông, Chư Prông, M'Đrắk, Kdăm...)
        bool minorityCluster = false;
        if (vMinorityNames && _spellingEndIndex >= 2 && IS_CONSONANT(CHR(0))) {
            for (i = 0; i < _minorityConsonantTable.size(); i++) {
                vector<Uint16>& cluster = _minorityConsonantTable[i];
                if (_spellingEndIndex < (int)cluster.size())
                    continue;
                for (j = 0; j < (int)cluster.size() && cluster[j] == CHR(j); j++);
                if (j == (int)cluster.size()) {
                    minorityCluster = true;
                    break;
                }
            }
            if (!minorityCluster)
                j = 0;
        }
        //Check first consonant
        if (!minorityCluster && IS_CONSONANT(CHR(0))) {
            for (i = 0; i < _consonantTable.size(); i++) {
                _spellingFlag = false;
                if (_spellingEndIndex < _consonantTable[i].size())
                    _spellingFlag = true;
                for (j = 0; j < _consonantTable[i].size(); j++) {
                    if (_spellingEndIndex > j &&
                        (_consonantTable[i][j] & ~(vQuickStartConsonant ? END_CONSONANT_MASK : 0)) != CHR(j) &&
                        (_consonantTable[i][j] & ~((vAllowConsonantZFWJ || vMinorityNames) ? CONSONANT_ALLOW_MASK : 0)) != CHR(j)) {
                        _spellingFlag = true;
                        break;
                    }
                }
                if (_spellingFlag)
                    continue;
                
                break;
            }
        }
        
        if (j == _spellingEndIndex){ //for "d" case
            _spellingOK = true;
        }
        
        //check next vowel
        k = j;
        VSI = k;
        //August 23rd, 2019: fix case "que't"
        if (CHR(VSI) == KEY_U && k > 0 && k < _spellingEndIndex-1 && CHR(VSI-1) == KEY_Q) {
            k = k + 1;
            j = k;
            VSI = k;
        } else if (_index >= 2 && CHR(0) == KEY_G && CHR(1) == KEY_I && IS_CONSONANT(CHR(2))) {
            VSI = k = j = 1; //Sep 28th: fix gìn
        }
        for (l = 0; l < 3; l++) {
            if (k < _spellingEndIndex && !IS_CONSONANT(CHR(k))) {
                k++;
                VEI = k;
            }
        }
        if (k > j) { //has vowel,
            _spellingVowelOK = false;
            //check correct combined vowel
            if (k - j > 1 && forceCheckVowel) {
                vector<vector<Uint32>>& vowelSet = _vowelCombine[CHR(j)];
                for (l = 0; l < vowelSet.size(); l++) {
                    _spellingFlag = false;
                    for (ii = 1; ii < vowelSet[l].size(); ii++) {
                        if (j + ii - 1 < _spellingEndIndex && vowelSet[l][ii] != ((CHR(j + ii - 1) | (TypingWord[j + ii - 1] & TONEW_MASK) | (TypingWord[j + ii - 1] & TONE_MASK)))) {
                            _spellingFlag = true;
                            break;
                        }
                    }
                    if (_spellingFlag || (k < _spellingEndIndex && !vowelSet[l][0]) || (j + ii - 1 < _spellingEndIndex && !IS_CONSONANT(CHR(j + ii - 1))))
                        continue;
                    
                    _spellingVowelOK = true;
                    break;
                }
            } else if (!IS_CONSONANT(CHR(j))) {
                _spellingVowelOK = true;
            }
            
            //continue check last consonant
            for (ii = 0; ii < _endConsonantTable.size(); ii++) {
                _spellingFlag = false;
   
                for (j = 0; j < _endConsonantTable[ii].size(); j++) {
                    if (_spellingEndIndex > k+j &&
                        (_endConsonantTable[ii][j] & ~(vQuickEndConsonant ? END_CONSONANT_MASK : 0)) != CHR(k + j)) {
                        _spellingFlag = true;
                        break;
                    }
                }
                if (_spellingFlag)
                    continue;
                
                if (k + j >= _spellingEndIndex) {
                    _spellingOK = true;
                    break;
                }
            }
            
            //quick end consonant "k", "h" that can't be "ch", "nh" here ("ăk", "ơk"...): it is a normal "k", "h"
            if (_spellingOK && vQuickEndConsonant && k + 1 == _spellingEndIndex &&
                (CHR(k) == KEY_K || CHR(k) == KEY_H) && !canQuickEndToCHNH(TypingWord[k - 1])) {
                _spellingOK = false;
            }
            
            //"ăk": Tây Nguyên place names (Đắk Lắk, Đắk Nông, Đắk Mil)
            if (!_spellingOK && k - VSI == 1 && k + 1 == _spellingEndIndex && CHR(k) == KEY_K &&
                (TypingWord[VSI] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) == (KEY_A | TONEW_MASK)) {
                _spellingOK = true;
            }
            
            //ethnic minority names: end consonant "k", "h", "l", "r" (Krông Búk, Chư Păh, Ea Tul, Ia Dêr)
            if (!_spellingOK && vMinorityNames && k + 1 == _spellingEndIndex &&
                (CHR(k) == KEY_K || CHR(k) == KEY_H || CHR(k) == KEY_L || CHR(k) == KEY_R)) {
                _spellingOK = true;
            }
            
            if (_spellingOK && k < _spellingEndIndex) {
                Uint16 end1 = CHR(k), end2 = (k + 1 < _spellingEndIndex) ? CHR(k + 1) : 0;
                bool quickCHNH = vQuickEndConsonant && !end2 && canQuickEndToCHNH(TypingWord[k - 1]);
                bool endCH = (end1 == KEY_C && end2 == KEY_H) || (quickCHNH && end1 == KEY_K);
                bool endNH = (end1 == KEY_N && end2 == KEY_H) || (quickCHNH && end1 == KEY_H);
                bool endNG = (end1 == KEY_N && end2 == KEY_G) || (vQuickEndConsonant && end1 == KEY_G && !end2);
                bool endC = end1 == KEY_C && !end2;
                bool endP = end1 == KEY_P && !end2;
                bool endT = end1 == KEY_T && !end2;
                bool endK = end1 == KEY_K && !end2;
                
                //end consonant "c", "ch", "p", "t", "k" can not use with "~", "`", "?" (also when the mark was typed before: "lafc")
                if (endCH || endC || endP || endT || endK) {
                    for (ii = 0; ii < _spellingEndIndex; ii++) {
                        if (TypingWord[ii] & (MARK2_MASK | MARK3_MASK | MARK4_MASK)) {
                            _spellingOK = false;
                            break;
                        }
                    }
                }
                
                //rhymes that don't exist (same as UniKey): "ơc", "ơng", "ơch", "ơnh", "ưp", "ưch", "ưnh", "ăch", "ănh", "âch", "ânh"
                if (_spellingOK && k - VSI == 1 && !vMinorityNames) { //(ethnic minority names have them: Klơng)
                    Uint32 vowel = TypingWord[VSI] & (CHAR_MASK | TONE_MASK | TONEW_MASK);
                    if (vowel == (KEY_O | TONEW_MASK)) {
                        _spellingOK = !(endC || endCH || endNH || endNG);
                    } else if (vowel == (KEY_U | TONEW_MASK)) {
                        _spellingOK = !(endP || endCH || endNH);
                    } else if (vowel == (KEY_A | TONEW_MASK) && end1 == KEY_K && !end2) {
                        _spellingOK = true; //"ăk" (with quick end consonant "k" is "ch", but "ăch" doesn't exist)
                    } else if (vowel == (KEY_A | TONEW_MASK) || vowel == (KEY_A | TONE_MASK)) {
                        _spellingOK = !(endCH || endNH);
                    }
                }
            }
        }
    } else {
        _spellingOK = true;
    }
    tempDisableKey = !(_spellingOK && _spellingVowelOK);
    
    //cout<<"spelling vowel: "<<(_spellingVowelOK ? "OK": "Err")<<endl;
    //cout<<"spelling: "<<(_spellingOK ? "OK": "Err")<<endl<<endl;
}

void checkGrammar(const int& deltaBackSpace) {
    if (_index <= 1 || _index >= MAX_BUFF)
        return;
    
    findAndCalculateVowel(true);
    if (vowelCount == 0)
        return;
    
    isCheckedGrammar = false;
    
    l = VSI;
    
    //if N key for case: "thuơn", "ưoi", "ưom", "ưoc"
    if (_index >= 3) {
        for (i = _index-1; i >= 0; i--) {
            if (CHR(i) == KEY_N || CHR(i) == KEY_C || CHR(i) == KEY_I ||
                CHR(i) == KEY_M || CHR(i) == KEY_P || CHR(i) == KEY_T) {
                if (i - 2 >= 0 && CHR(i - 1) == KEY_O && CHR(i - 2) == KEY_U) {
                    if ((TypingWord[i-1] & TONEW_MASK) ^ (TypingWord[i-2] & TONEW_MASK)) {
                        TypingWord[i - 2] |= TONEW_MASK;
                        TypingWord[i - 1] |= TONEW_MASK;
                        isCheckedGrammar = true;
                        break;
                    }
                }
            }
        }
    }
    
    //check mark
    if (_index >= 2) {
        for (i = l; i <= VEI; i++) {
            if (TypingWord[i] & MARK_MASK) {
                Uint32 mark = TypingWord[i] & MARK_MASK;
                TypingWord[i] &= ~MARK_MASK;
                insertMark(mark, false);
                if (i != vowelWillSetMark)
                    isCheckedGrammar = true;
                break;
            }
        }
    }
    
    //re-arrange data to sendback
    if (isCheckedGrammar) {
        if (hCode ==vDoNothing)
            hCode = vWillProcess;
        hBPC = 0;
        
        for (i = _index - 1; i >= l; i--) {
            hBPC++;
            hData[_index - 1 - i] = GET(TypingWord[i]);
        }
        hNCC = hBPC;
        hBPC += deltaBackSpace;
        hExt = 4;
    }
}

void insertKey(const Uint16& keyCode, const bool& isCaps, const bool& isCheckSpelling=true) {
    if (_index >= MAX_BUFF) {
        _longWordHelper.push_back(TypingWord[0]); //save long word
        //left shift
        for (iii = 0; iii < MAX_BUFF - 1; iii++) {
            TypingWord[iii] = TypingWord[iii + 1];
        }
        setKeyData(_index-1, keyCode, isCaps);
    } else {
        setKeyData(_index++, keyCode, isCaps);
    }
    
    if (vCheckSpelling && isCheckSpelling)
        checkSpelling();
    
    //allow d after consonant
    if (keyCode == KEY_D && _index - 2 >= 0 && IS_CONSONANT(CHR(_index - 2)))
        tempDisableKey = false;
}

void insertState(const Uint16& keyCode, const bool& isCaps) {
    if (_stateIndex >= MAX_BUFF) {
        //left shift
        for (iii = 0; iii < MAX_BUFF - 1; iii++) {
            KeyStates[iii] = KeyStates[iii + 1];
        }
        KeyStates[_stateIndex-1] = keyCode | (isCaps ? CAPS_MASK : 0);
    } else {
        KeyStates[_stateIndex++] = keyCode | (isCaps ? CAPS_MASK : 0);
    }
}

/**
 * Make the saved key strokes match the current word.
 * Needed after Backspace (one character may come from several keys: u + w + s = "ứ") and when a previous
 * word is restored: otherwise "restore if wrong spelling" deletes _index characters but sends back
 * key strokes of another length, then characters are lost or duplicated ("chứ" -> "chứu").
 */
static void syncKeyStatesWithWord() {
    //rebuild the keys of each character with the current input type: "đôi" -> d9o6i (VNI) / ddooi (Telex),
    //marks are typed at the end of the word: "đỗi" -> d9o6i4. Before, only letters were kept ("doi"),
    //then restoring a wrong word lost its marks: "đôi" + "44" -> "doi4" instead of "d9o6i4"
    bool vni = (vInputType == vVNI);
    Uint32 markKey = 0;
    int count = 0;
    #define PUSH_KEY(K) do { if (count < MAX_BUFF) KeyStates[count++] = (K); } while (0)
    for (int k = 0; k < _index && k < MAX_BUFF; k++) {
        Uint32 data = TypingWord[k];
        Uint16 ch = CHR(k);
        Uint32 caps = data & CAPS_MASK;
        if (data & CHAR_CODE_MASK) { //not a key (should not happen): keep as it is
            PUSH_KEY(data);
            continue;
        }
        if ((data & STANDALONE_MASK) && !vni && (data & TONEW_MASK) && ch == KEY_U) {
            PUSH_KEY(KEY_W | caps); //"w" alone -> "ư"
        } else {
            PUSH_KEY(ch | caps);
            if (data & TONE_MASK) {
                if (vni) PUSH_KEY(ch == KEY_D ? KEY_9 : KEY_6);
                else PUSH_KEY(ch | caps); //aa ee oo dd
            } else if (data & TONEW_MASK) {
                if (vni) PUSH_KEY(ch == KEY_A ? KEY_8 : KEY_7);
                else PUSH_KEY(KEY_W | caps); //aw ow uw
            }
        }
        switch (data & MARK_MASK) {
            case MARK1_MASK: markKey = ProcessingChar[vInputType][0]; break;
            case MARK2_MASK: markKey = ProcessingChar[vInputType][1]; break;
            case MARK3_MASK: markKey = ProcessingChar[vInputType][2]; break;
            case MARK4_MASK: markKey = ProcessingChar[vInputType][3]; break;
            case MARK5_MASK: markKey = ProcessingChar[vInputType][4]; break;
        }
    }
    if (markKey)
        PUSH_KEY(markKey);
    #undef PUSH_KEY
    _stateIndex = (Byte)count;
}

/**
 * Vowel group made of the same vowel repeated ("uu", "uuu"...): not a Vietnamese vowel group,
 * keep the mark on the first vowel instead of moving it while typing.
 */
static bool isRepeatedVowelGroup() {
    if (vowelCount < 2) return false;
    for (int k = VSI + 1; k <= VEI; k++) {
        if ((TypingWord[k] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) != (TypingWord[VSI] & (CHAR_MASK | TONE_MASK | TONEW_MASK)))
            return false;
    }
    //"oo" (xoong, boong) has its own rule
    return !(vowelCount == 2 && CHR(VSI) == KEY_O);
}

/**
 * "Gõ dấu tự do" is off: a mark/tone key only works right after the vowel it changes.
 * Return false if the key must be typed as a normal letter.
 */
static bool isMarkKeyPositionValid(const Uint16& data) {
    if (vFreeMarkPosition || _index == 0)
        return true;
    int keyIndex = -1;
    for (int k = 0; k < 11; k++) {
        if (ProcessingChar[vInputType][k] == data) {
            keyIndex = k;
            break;
        }
    }
    if (keyIndex < 0)
        return true;
    Uint16 last = CHR(_index - 1);
    bool lastIsVowel = !IS_CONSONANT(last);
    bool vni = (vInputType == vVNI);
    switch (keyIndex) {
        case 0: case 1: case 2: case 3: case 4: //tone: s f r x j / 1 2 3 4 5
            return lastIsVowel;
        case 5: //Telex a (â) / VNI 6 (â ê ô)
            return vni ? (last == KEY_A || last == KEY_E || last == KEY_O) : last == KEY_A;
        case 6: //Telex o (ô)
            return last == KEY_O;
        case 7: //Telex e (ê) / VNI 7 (ư ơ)
            return vni ? (last == KEY_O || last == KEY_U) : last == KEY_E;
        case 8: { //Telex w (ư ơ ă) / VNI 8 (ă)
            if (vni)
                return last == KEY_A;
            bool hasVowel = false;
            for (int k = 0; k < _index; k++) {
                if (!IS_CONSONANT(CHR(k))) {
                    hasVowel = true;
                    break;
                }
            }
            //"w" alone (tw -> tư) is a new letter, not a mark
            return !hasVowel || last == KEY_A || last == KEY_O || last == KEY_U;
        }
        case 9: //d (đ) / VNI 9
            return last == KEY_D;
        default: //remove mark: z / 0
            return true;
    }
}

void saveWord() {
    //save word history
    if (hCode != vReplaceMaro) {
        if (_index > 0) {
            if (_longWordHelper.size() > 0) { //save long word first
                _typingStatesData.clear();
                for (i = 0; i < _longWordHelper.size(); i++) {
                    if (i != 0 && i % MAX_BUFF == 0) { //save if overflow
                        _typingStates.push_back(_typingStatesData);
                        _typingStatesData.clear();
                    }
                    _typingStatesData.push_back(_longWordHelper[i]);
                }
                _typingStates.push_back(_typingStatesData);
                _longWordHelper.clear();
            }
            
            //save current word
            _typingStatesData.clear();
            for (i = 0; i < _index; i++) {
                _typingStatesData.push_back(TypingWord[i]);
            }
            _typingStates.push_back(_typingStatesData);
        }
    } else { //save macro words
        _typingStatesData.clear();
        for (i = 0; i < hMacroData.size(); i++) {
            if (i != 0 && i % MAX_BUFF == 0) { //break if overflow
                _typingStates.push_back(_typingStatesData);
                _typingStatesData.clear();
            }
            _typingStatesData.push_back(hMacroData[i]);
        }
        _typingStates.push_back(_typingStatesData);
    }
}

void saveWord(const Uint32& keyCode, const int& count) {
    _typingStatesData.clear();
    for (i = 0; i < count; i++) {
        _typingStatesData.push_back(keyCode);
    }
    _typingStates.push_back(_typingStatesData);
}

void saveSpecialChar() {
    _typingStatesData.clear();
    for (i = 0; i < _specialChar.size(); i++) {
        _typingStatesData.push_back(_specialChar[i]);
    }
    _typingStates.push_back(_typingStatesData);
    _specialChar.clear();
}

void restoreLastTypingState() {
    if (_typingStates.size() > 0) {
        _typingStatesData = _typingStates.back();
        _typingStates.pop_back();
        if (_typingStatesData.size() > 0){
            if (_typingStatesData[0] == KEY_SPACE) {
                _spaceCount = (int)_typingStatesData.size();
                _index = 0;
            } else if (std::find(_charKeyCode.begin(), _charKeyCode.end(), (Uint16)_typingStatesData[0]) != _charKeyCode.end()) {
                _index = 0;
                _specialChar = _typingStatesData;
                checkSpelling();
            } else {
                for (i = 0; i < _typingStatesData.size(); i++) {
                    TypingWord[i] = _typingStatesData[i];
                }
                _index = (Byte)_typingStatesData.size();
            }
        }
    }
}

void startNewSession() {
    _index = 0;
    hBPC = 0;
    hNCC = 0;
    tempDisableKey = false;
    _tempDisableIndex = -1;
    _stateIndex = 0;
    _hasHandledMacro = false;
    _hasHandleQuickConsonant = false;
    _longWordHelper.clear();
}

/**
 * The text before the cursor changed without the engine (Ctrl + Backspace, cursor moved, other field...):
 * forget the words typed before too. startNewSession() keeps them so Backspace can go back into the previous
 * word, but here they are not before the cursor any more: Backspace brought back a word that wasn't there,
 * then the next mark key deleted the characters really there ("22" + Backspace + "o6i" -> "ồiôi").
 */
void vResetTyping() {
    startNewSession();
    _typingStatesData.clear();
    _typingStates.clear();
    _specialChar.clear();
    _spaceCount = 0;
    hMacroKey.clear();
}

void checkCorrectVowel(vector<vector<Uint16>>& charset, int& i, int& k, const Uint16& markKey) {
    //ignore "qu" case
    if (_index >= 2 && CHR(_index-1) == KEY_U && CHR(_index-2) == KEY_Q) {
        isCorect = false;
        return;
    }
    k = _index - 1;
    for (j = (int)charset[i].size() - 1; j >= 0; j--) {
        if ((charset[i][j] & ~(vQuickEndConsonant ? END_CONSONANT_MASK : 0)) != CHR(k)) {
            isCorect = false;
            return;
        }
        k--;
        if (k < 0)
            break;
    }
    
    //limit mark for end consonant "c", "ch", "p", "t": only "sắc" and "nặng" ("lạc", "hợp"; not "hõp", "huỳch")
    if (isCorect && charset[i].size() > 1 && (IS_KEY_F(markKey) || IS_KEY_X(markKey) || IS_KEY_R(markKey))) {
        for (j = 1; j < (int)charset[i].size(); j++) {
            Uint16 endKey = charset[i][j] & ~END_CONSONANT_MASK;
            if (endKey == KEY_C || endKey == KEY_T || endKey == KEY_P || endKey == KEY_K) {
                isCorect = false;
                break;
            }
        }
    }
    
    //end consonant "k", "h", "l", "r" (not a quick end consonant): "ăk" (Đắk Lắk) always,
    //the others only for ethnic minority names (Krông Búk, Ea Rốk, Đạ Tẻh)
    //(only a vowel + one of these consonants: "nh", "ch" also end with "h")
    if (isCorect && charset[i].size() == 2) {
        Uint16 lastKey = charset[i].back();
        if (lastKey == KEY_K || lastKey == KEY_H || lastKey == KEY_L || lastKey == KEY_R) {
            bool isAK = lastKey == KEY_K && charset[i][0] == KEY_A && (TypingWord[_index - 2] & TONEW_MASK);
            if (!isAK && !vMinorityNames)
                isCorect = false;
        }
    }
    
    if (isCorect && k >= 0) {
        if (CHR(k) == CHR(k+1)) {
            isCorect = false;
        }
    }
}

Uint32 getCharacterCode(const Uint32& data) {
    capsElem = (data & CAPS_MASK) ? 0 : 1;
    key = data & CHAR_MASK;
    if (data & MARK_MASK) { //has mark
        markElem = -2;
        switch (data & MARK_MASK) {
            case MARK1_MASK:
                markElem = 0;
                break;
            case MARK2_MASK:
                markElem = 2;
                break;
            case MARK3_MASK:
                markElem = 4;
                break;
            case MARK4_MASK:
                markElem = 6;
                break;
            case MARK5_MASK:
                markElem = 8;
                break;
        }
        markElem += capsElem;
        
        switch (key) {
            case KEY_A:
            case KEY_O:
            case KEY_U:
            case KEY_E:
                if ((data & TONE_MASK) == 0 && (data & TONEW_MASK) == 0)
                    markElem += 4;
                break;
        }
        
        if (data & TONE_MASK) {
            key |= TONE_MASK;
        } else if (data & TONEW_MASK) {
            key |= TONEW_MASK;
        }
        if (_codeTable[vCodeTable].find(key) == _codeTable[vCodeTable].end())
            return data; //not found
        
        return _codeTable[vCodeTable][key][markElem] | CHAR_CODE_MASK;
    } else { //doesn't has mark
        if (_codeTable[vCodeTable].find(key) == _codeTable[vCodeTable].end())
            return data; //not found
        
        if (data & TONE_MASK) {
            return _codeTable[vCodeTable][key][capsElem] | CHAR_CODE_MASK;
        } else if (data & TONEW_MASK) {
            return _codeTable[vCodeTable][key][capsElem + 2] | CHAR_CODE_MASK;
        } else {
            return data; //not found
        }
    }
    
    return 0;
}

void findAndCalculateVowel(const bool& forGrammar) {
    vowelCount = 0;
    VSI = VEI = 0;
    for (iii = _index - 1; iii >= 0; iii--) {
        if (IS_CONSONANT(CHR(iii))) {
            if (vowelCount > 0)
                break;
        } else {  //is vowel
            if (vowelCount == 0)
                VEI = iii;
            if (!forGrammar) {
                if ((iii-1 >= 0 && (CHR(iii) == KEY_I && CHR(iii-1) == KEY_G)) ||
                    (iii-1 >= 0 && (CHR(iii) == KEY_U && CHR(iii-1) == KEY_Q))) {
                    break;
                }
            }
            VSI = iii;
            vowelCount++;
        }
    }
    //August 26th, 2019: don't count "u" at "q u" as a vowel
    if (VSI - 1 >= 0 && CHR(VSI) == KEY_U && CHR(VSI-1) == KEY_Q) {
        VSI++;
        vowelCount--;
    }
}

void removeMark() {
    findAndCalculateVowel(true);
    isChanged = false;
    if (_index > 0) {
        for (i = VSI; i <= VEI; i++) {
            if (TypingWord[i] & MARK_MASK) {
                TypingWord[i] &= ~MARK_MASK;
                isChanged = true;
            }
        }
    }
    if (isChanged) {
        hCode = vWillProcess;
        hBPC = 0;
        
        for (i = _index - 1; i >= VSI; i--) {
            hBPC++;
            hData[_index - 1 - i] = GET(TypingWord[i]);
        }
        hNCC = hBPC;
    } else {
        hCode = vDoNothing;
    }
}

bool canHasEndConsonant() {
    vector<vector<Uint32>>& vo = _vowelCombine[CHR(VSI)];
    for (ii = 0; ii < vo.size(); ii++) {
        kk = VSI;
        for (iii = 1; iii < vo[ii].size(); iii++) {
            if (kk > VEI || ((CHR(kk) | (TypingWord[kk] & TONE_MASK) | (TypingWord[kk] & TONEW_MASK)) != vo[ii][iii])) {
                break;
            }
            kk++;
        }
        if (iii >= vo[ii].size()) {
            return vo[ii][0] == 1;
        }
    }
    return false;
}

void handleModernMark() {
    //default
    VWSM = VEI;
    hBPC = (_index - VEI);
    
    //rule 2
    if (vowelCount == 3 && ((CHR(VSI) == KEY_O && CHR(VSI+1) == KEY_A && CHR(VSI+2) == KEY_I) ||
                            (CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_Y && CHR(VSI+2) == KEY_U) ||
                            (CHR(VSI) == KEY_O && CHR(VSI+1) == KEY_E && CHR(VSI+2) == KEY_O) ||
                            (CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_Y && CHR(VSI+2) == KEY_A))) {
        VWSM = VSI + 1;
        hBPC = _index - VWSM;
    } else if ((CHR(VSI) == KEY_O && CHR(VSI+1) == KEY_I) ||
               (CHR(VSI) == KEY_A && CHR(VSI+1) == KEY_I) ||
               (CHR(VSI)== KEY_U && CHR(VSI+1) == KEY_I) ) {
        
        VWSM = VSI;
        hBPC = _index - VWSM;
    } else if (CHR(VEI-1) == KEY_A && CHR(VEI) == KEY_Y) {
        VWSM = VEI - 1;
        hBPC = (_index - VEI) + 1;
    } else if (CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_O) {
        VWSM = VSI + 1;
        hBPC = _index - VWSM;
    } else if (CHR(VSI+1) == KEY_O || CHR(VSI+1) == KEY_U) {
        VWSM = VEI - 1;
        hBPC = (_index - VEI) + 1;
    } else if (CHR(VSI) == KEY_O || CHR(VSI) == KEY_U) {
        VWSM = VEI;
        hBPC = (_index - VEI);
    }
    
    //rule 3.1
    if ((CHR(VSI) == KEY_I && (TypingWord[VSI+1] & (KEY_E | TONE_MASK))) ||
        (CHR(VSI) == KEY_Y && (TypingWord[VSI+1] & (KEY_E | TONE_MASK))) ||
        (CHR(VSI) == KEY_U && (TypingWord[VSI+1] == (KEY_O | TONE_MASK))) ||
        ((TypingWord[VSI] == (KEY_U | TONEW_MASK)) && (TypingWord[VSI+1] == (KEY_O | TONEW_MASK)))){
        
        if (VSI+2 < _index) {
            if (CHR(VSI+2) == KEY_P || CHR(VSI+2) == KEY_T ||
                CHR(VSI+2) == KEY_M || CHR(VSI+2) == KEY_N ||
                CHR(VSI+2) == KEY_O || CHR(VSI+2) == KEY_U ||
                CHR(VSI+2) == KEY_I || CHR(VSI+2) == KEY_C ||
                (VSI+3 < _index && CHR(VSI+2) == KEY_C && CHR(VSI+2) == KEY_H) ||
                (VSI+3 < _index && CHR(VSI+2) == KEY_N && CHR(VSI+2) == KEY_H) ||
                (VSI+3 < _index && CHR(VSI+2) == KEY_N && CHR(VSI+2) == KEY_G)) {
                
                VWSM = VSI + 1;
                hBPC = _index - VWSM;
            } else {
                VWSM = VSI;
                hBPC = _index - VWSM;
            }
        } else {
            VWSM = VSI;
            hBPC = _index - VWSM;
        }
    }
    //rule 3.2
    else if ((CHR(VSI) == KEY_I && (CHR(VSI) == KEY_A)) ||
             (CHR(VSI) == KEY_Y && (CHR(VSI) == KEY_A)) ||
             (CHR(VSI) == KEY_U && (CHR(VSI) == KEY_A)) ||
             (CHR(VSI) == KEY_U && (TypingWord[VSI+1] == (KEY_U | TONEW_MASK)))){
        
        VWSM = VSI;
        hBPC = _index - VWSM;
    }
    
    //rule 4
    if (vowelCount == 2) {
        if (((CHR(VSI) == KEY_I) && (CHR(VSI+1) == KEY_A)) ||
            ((CHR(VSI) == KEY_I) && (CHR(VSI+1) == KEY_U)) ||
            ((CHR(VSI) == KEY_I) && (CHR(VSI+1) == KEY_O))) {
            
            if (VSI == 0 || (CHR(VSI-1) != KEY_G)) { //dont have G
                VWSM = VSI;
                hBPC = _index - VWSM;
            } else {
                VWSM = VSI + 1;
                hBPC = _index - VWSM;
            }
        } else if ((CHR(VSI) == KEY_U) && (CHR(VSI+1) == KEY_A)) {
            if (VSI == 0 || (CHR(VSI-1) != KEY_Q)) { //dont have Q
                if (VEI + 1 >= _index || !canHasEndConsonant()) {
                    VWSM = VSI;
                    hBPC = _index - VWSM;
                }
            } else {
                VWSM = VSI + 1;
                hBPC = _index - VWSM;
            }
        } else if ((CHR(VSI) == KEY_O) && (CHR(VSI+1) == KEY_O)) { //thoong
            VWSM = VEI;
            hBPC = _index - VWSM;
        }
    }
    
    //repeated vowel (đuuu): keep mark on the first vowel
    if (isRepeatedVowelGroup()) {
        VWSM = VSI;
        hBPC = _index - VWSM;
    }
}

void handleOldMark() {
    //default
    if (vowelCount == 0 && CHR(VEI) == KEY_I)
        VWSM = VEI;
    else
        VWSM = VSI;
    hBPC = (_index - VWSM);
    
    //rule 2
    //(3 vowels: Vietnamese groups start with o / u / i / y: "oai", "uya", "uyu", "oeo"... Not "lại" + "u": the mark
    //stayed on "a" with modern orthography but went to "i" here: "laịu")
    bool glideFirst = CHR(VSI) == KEY_O || CHR(VSI) == KEY_U || CHR(VSI) == KEY_I || CHR(VSI) == KEY_Y;
    if ((vowelCount == 3 && glideFirst) || (VEI + 1 < _index && IS_CONSONANT(CHR(VEI + 1)) && canHasEndConsonant())) {
        VWSM = VSI + 1;
        hBPC = _index - VWSM;
    }
    
    //rule 3
    for (ii = VSI; ii <= VEI; ii++) {
        if ((CHR(ii) == KEY_E && TypingWord[ii] & TONE_MASK) || (CHR(ii) == KEY_O && TypingWord[ii] & TONEW_MASK)) {
            VWSM = ii;
            hBPC = _index - VWSM;
            break;
        }
    }
    
    //repeated vowel (đuuu): keep mark on the first vowel
    if (isRepeatedVowelGroup()) {
        VWSM = VSI;
        hBPC = _index - VWSM;
    }
    
    hNCC = hBPC;
}

/**
 * Vowel group that is (or can still become, adding â ê ô / ă ơ ư) a Vietnamese vowel group: "oa", "ươi", "uyê",
 * also "ie" (-> "iê"), "ưo" (-> "ươ") while the word is typed.
 * Other groups ("tí" + "ue", "mú" + "oa", "đao" + 6 -> "aô") are not Vietnamese words: no mark is added there (the key
 * is typed as it is, like EVKey: "đao6"), and a mark already there stays on the first vowel ("tíue", "múoa"),
 * the rules of Vietnamese groups put it in strange places ("tiúe", "muóa").
 */
static bool isVietnameseVowelGroup(const int& from, const int& to) {
    static const char* groups[] = {
        "ai", "ao", "au", "ay", "Au", "Ay", "eo", "Eu", "ia", "iE", "iu", "oa", "oB", "oe", "oi", "Oi", "Pi", "oo",
        "ua", "uA", "uE", "ui", "uO", "uP", "WP", "Wa", "Wi", "Wu", "uy", "yE",
        "oai", "oay", "oao", "oeo", "uAy", "uOi", "WPi", "WPu", "uya", "uyE", "uyu", "iEu", "yEu"
    };
    if (to - from + 1 > 3)
        return false;
    char group[4] = { 0 };
    for (int v = from; v <= to; v++) {
        Uint16 letter = CHR(v);
        bool hat = (TypingWord[v] & TONE_MASK) != 0, horn = (TypingWord[v] & TONEW_MASK) != 0;
        char c;
        switch (letter) {
            case KEY_A: c = hat ? 'A' : (horn ? 'B' : 'a'); break;
            case KEY_E: c = hat ? 'E' : 'e'; break;
            case KEY_O: c = hat ? 'O' : (horn ? 'P' : 'o'); break;
            case KEY_U: c = horn ? 'W' : 'u'; break;
            case KEY_I: c = 'i'; break;
            case KEY_Y: c = 'y'; break;
            default: return true; //not a vowel letter: don't change anything
        }
        group[v - from] = c;
    }
    //same letters; a shape typed must be the shape of the group ("aô" never, "ie" may get its "ê")
    auto baseOf = [](char c) -> char {
        switch (c) { case 'A': case 'B': return 'a'; case 'E': return 'e'; case 'O': case 'P': return 'o'; case 'W': return 'u'; }
        return c;
    };
    int count = to - from + 1;
    for (const char* g : groups) {
        if ((int)strlen(g) != count) continue;
        bool match = true;
        for (int v = 0; v < count && match; v++)
            match = baseOf(g[v]) == baseOf(group[v]) && (group[v] == baseOf(group[v]) || group[v] == g[v]);
        if (match) return true;
    }
    return false;
}

/**
 * After a mark / shape key: the vowel group of the word can still be Vietnamese
 * (trailing repeated vowels "màyy", "đùuu" are not counted, like insertMark)
 */
static bool wordVowelsCanBeVietnamese() {
    findAndCalculateVowel();
    if (vowelCount <= 1)
        return true;
    int last = VEI;
    while (last > VSI &&
           (TypingWord[last] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) == (TypingWord[last - 1] & (CHAR_MASK | TONE_MASK | TONEW_MASK)))
        last--;
    if (last == VSI)
        return true;
    return isVietnameseVowelGroup(VSI, last);
}

void insertMark(const Uint32& markMask, const bool& canModifyFlag) {
    vowelCount = 0;
    
    if (canModifyFlag)
        hCode = vWillProcess;
    hBPC = hNCC = 0;
    
    findAndCalculateVowel();
    VWSM = 0;

    //trailing repeated vowel ("màyy", "đùuu"): not a Vietnamese vowel group, ignore the repeated
    //vowels to find the mark position, so the mark stays where it was ("maỳy" before)
    while (vowelCount > 1 &&
           (TypingWord[VEI] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) == (TypingWord[VEI - 1] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) &&
           !(vowelCount == 2 && CHR(VSI) == KEY_O)) { //"oo" (xoong, boong) has its own rule
        VEI--;
        vowelCount--;
    }
    //"gìi", "gìii": the extra "i" repeats the "i" of "gi", keep the mark on the "i" of "gi" ("giì" before)
    if (vowelCount == 1 && VSI >= 2 && CHR(VSI) == KEY_I && CHR(VSI - 2) == KEY_G &&
        (TypingWord[VSI] & (CHAR_MASK | TONE_MASK | TONEW_MASK)) == (TypingWord[VSI - 1] & (CHAR_MASK | TONE_MASK | TONEW_MASK))) {
        VSI--;
        VEI = VSI;
    }

    //detect mark position
    if (vowelCount == 1) {
        VWSM = VEI;
        hBPC = (_index - VEI);
    } else { //vowel = 2 or 3
        if (vUseModernOrthography == 0)
            handleOldMark();
        else
            handleModernMark();
        if (TypingWord[VEI] & TONE_MASK || TypingWord[VEI] & TONEW_MASK)
            vowelWillSetMark = VEI;
        if (vowelCount >= 2 && !isVietnameseVowelGroup(VSI, VEI)) { //("gì": no vowel counted, the "i" of "gi" has the mark) //not a Vietnamese word: mark on the first vowel ("tíue", "múoa")
            VWSM = VSI;
            hBPC = _index - VWSM;
        }
    }
    
    //send data
    kk = _index - 1 - VSI;
    //if duplicate same mark -> restore
    if (TypingWord[VWSM] & markMask) {
        
        TypingWord[VWSM] &= ~MARK_MASK;
        if (canModifyFlag)
            hCode = vRestore;
        for (ii = VSI; ii < _index; ii++) {
            TypingWord[ii] &= ~MARK_MASK;
            hData[kk--] = GET(TypingWord[ii]);
        }
        //_index = 0;
        tempDisableKey = true;
    } else {
        //remove other mark
        TypingWord[VWSM] &= ~MARK_MASK;
        
        //add mark
        TypingWord[VWSM] |= markMask;
        for (ii = VSI; ii < _index; ii++) {
            if (ii != VWSM) { //remove mark for other vowel
                TypingWord[ii] &= ~MARK_MASK;
            }
            hData[kk--] = GET(TypingWord[ii]);
        }
        
        hBPC = _index - VSI;
    }
    hNCC = hBPC;
}

void insertD(const Uint16& data, const bool& isCaps) {
    hCode = vWillProcess;
    hBPC = 0;
    for (ii = _index - 1; ii >= 0; ii--) {
        hBPC++;
        if (CHR(ii) == KEY_D) { //reverse unicode char
            if (TypingWord[ii] & TONE_MASK) {
                //restore and disable temporary
                hCode = vRestore;
                TypingWord[ii] &= ~TONE_MASK;
                hData[_index - 1 - ii] = TypingWord[ii];
                tempDisableKey = true;
                break;
            } else {
                TypingWord[ii] |= TONE_MASK;
                hData[_index - 1 - ii] = GET(TypingWord[ii]);
            }
            break;
        } else { //preresent old char
            hData[_index - 1 - ii] = GET(TypingWord[ii]);
        }
    }
    hNCC = hBPC;
}

void insertAOE(const Uint16& data, const bool& isCaps) {
    findAndCalculateVowel();
    
    //remove W tone
    int toneWRemovedFrom = -1;
    for (ii = VSI; ii <= VEI; ii++) {
        if ((TypingWord[ii] & TONEW_MASK) && toneWRemovedFrom < 0)
            toneWRemovedFrom = ii;
        TypingWord[ii] &= ~TONEW_MASK;
    }
    
    hCode = vWillProcess;
    hBPC = 0;
    
    for (ii = _index - 1; ii >= 0; ii--) {
        hBPC++;
        if (CHR(ii) == data) { //reverse unicode char
            if (TypingWord[ii] & TONE_MASK) {
                //restore and disable temporary
                hCode = vRestore;
                TypingWord[ii] &= ~TONE_MASK;
                hData[_index - 1 - ii] = TypingWord[ii];
                //_index = 0;
                if (data != KEY_O) //case thoòng
                    tempDisableKey = true;
                break;
            } else {
                TypingWord[ii] |= TONE_MASK;
                if (!IS_KEY_D(data))
                    TypingWord[ii] &= ~TONEW_MASK;
                hData[_index - 1 - ii] = GET(TypingWord[ii]);
                
            }
            break;
        } else { //preresent old char
            hData[_index - 1 - ii] = GET(TypingWord[ii]);
        }
    }
    //a vowel before the changed one lost its horn ("ươ" + "o" -> "uô", was "ưô" on screen): send it again too
    for (ii = ii - 1; toneWRemovedFrom >= 0 && ii >= toneWRemovedFrom; ii--) {
        hBPC++;
        hData[_index - 1 - ii] = GET(TypingWord[ii]);
    }
    hNCC = hBPC;
}

void insertW(const Uint16& data, const bool& isCaps) {
    isRestoredW = false;
    
    findAndCalculateVowel();
    
    //remove ^ tone
    for (ii = VSI; ii <= VEI; ii++) {
        TypingWord[ii] &= ~TONE_MASK;
    }
    
    if (vowelCount > 1) {
        hBPC = _index - VSI;
        hNCC = hBPC;
        
        if (((TypingWord[VSI] & TONEW_MASK) && (TypingWord[VSI+1] & TONEW_MASK)) ||
            ((TypingWord[VSI] & TONEW_MASK) && CHR(VSI+1) == KEY_I) ||
            ((TypingWord[VSI] & TONEW_MASK) && CHR(VSI+1) == KEY_A) ||
            ((TypingWord[VSI] & TONEW_MASK) && CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_U)){ //"đưu" + 7 -> "đuu7" (like "đưa" + 7)
            //restore and disable temporary
            hCode = vRestore;
            
            for (ii = VSI; ii < _index; ii++) {
                if ((TypingWord[ii] & STANDALONE_MASK) && (TypingWord[ii] & TONEW_MASK) && CHR(ii) == KEY_U &&
                    !(TypingWord[ii] & MARK_MASK)) {
                    //"ư" typed with "w" alone goes back to "w" ("wuw" -> "wuw", not "uuw"; "wiw" -> "wiw", not "uiw")
                    //(with a mark: "w" can't keep it, stays "ù")
                    TypingWord[ii] = KEY_W | (TypingWord[ii] & CAPS_MASK);
                } else {
                    TypingWord[ii] &= ~TONEW_MASK;
                }
                hData[_index - 1 - ii] = GET(TypingWord[ii]) & ~STANDALONE_MASK;
            }
            isRestoredW = true;
            tempDisableKey = true;
        } else {
            hCode = vWillProcess;
            
            if ((CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_O)) {
                if (VSI - 2 >= 0 && TypingWord[VSI - 2] == KEY_T && TypingWord[VSI - 1] == KEY_H) {
                    TypingWord[VSI+1] |= TONEW_MASK;
                    if (VSI + 2 < _index && CHR(VSI+2) == KEY_N) {
                        TypingWord[VSI] |= TONEW_MASK;
                    }
                } else if (VSI - 1 >= 0 && TypingWord[VSI - 1] == KEY_Q) {
                    TypingWord[VSI+1] |= TONEW_MASK;
                } else {
                    TypingWord[VSI] |= TONEW_MASK;
                    TypingWord[VSI+1] |= TONEW_MASK;
                }
            } else if ((CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_A) ||
                       (CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_I) ||
                       (CHR(VSI) == KEY_U && CHR(VSI+1) == KEY_U) ||
                       (CHR(VSI) == KEY_O && CHR(VSI+1) == KEY_I)) {
                TypingWord[VSI] |= TONEW_MASK;
            } else if ((CHR(VSI) == KEY_I && CHR(VSI+1) == KEY_O) ||
                       (CHR(VSI) == KEY_O && CHR(VSI+1) == KEY_A)) {
                TypingWord[VSI+1] |= TONEW_MASK;
            } else {
                //don't do anything
                tempDisableKey = true;
                isChanged = false;
                hCode = vDoNothing;
            }
            
            for (ii = VSI; ii < _index; ii++) {
                hData[_index - 1 - ii] = GET(TypingWord[ii]);
            }
        }
        
        return;
    }
    
    hCode = vWillProcess;
    hBPC = 0;
    
    for (ii = _index - 1; ii >= 0; ii--) {
        if (ii < VSI)
            break;
        hBPC++;
        switch (CHR(ii)) {
            case KEY_A:
            case KEY_U:
            case KEY_O:
                if (TypingWord[ii] & TONEW_MASK) {
                    //restore and disable temporary
                    if (TypingWord[ii] & STANDALONE_MASK) {
                        hCode = vWillProcess;
                        if (CHR(ii) == KEY_U){
                            TypingWord[ii] = KEY_W | ((TypingWord[ii] & CAPS_MASK) ? CAPS_MASK : 0);
                        } else if (CHR(ii) == KEY_O) {
                            hCode = vRestore;
                            TypingWord[ii] = KEY_O | ((TypingWord[ii] & CAPS_MASK) ? CAPS_MASK : 0);
                            isRestoredW = true;
                        }
                        hData[_index - 1 - ii] = TypingWord[ii];
                    } else {
                        hCode = vRestore;
                        TypingWord[ii] &= ~TONEW_MASK;
                        hData[_index - 1 - ii] = TypingWord[ii];
                        isRestoredW = true;
                        //_index++;
                    }
                    
                    tempDisableKey = true;
                } else {
                    TypingWord[ii] |= TONEW_MASK;
                    TypingWord[ii] &= ~TONE_MASK;
                    hData[_index - 1 - ii] = GET(TypingWord[ii]);
                }
                break;
                
            default:
                hData[_index - 1 - ii] = GET(TypingWord[ii]);
                break;
        }
    }
    hNCC = hBPC;
    
    if (isRestoredW) {
        //_index = 0;
    }
}

//this key added a standalone character ("w" -> "ư"): it is not on the screen yet
static bool _standaloneInserted = false;

void reverseLastStandaloneChar(const Uint32& keyCode, const bool& isCaps) {
    _standaloneInserted = true;
    hCode = vWillProcess;
    hBPC = 0;
    hNCC = 1;
    hExt = 4;
    TypingWord[_index - 1] = (keyCode | TONEW_MASK | STANDALONE_MASK | (isCaps ? CAPS_MASK : 0));
    hData[0] = GET(TypingWord[_index - 1]);
}

void checkForStandaloneChar(const Uint16& data, const bool& isCaps, const Uint32& keyWillReverse) {
    if (_index > 0 && CHR(_index - 1) == keyWillReverse && TypingWord[_index - 1] & TONEW_MASK) {
        hCode = vWillProcess;
        hBPC = 1;
        hNCC = 1;
        TypingWord[_index - 1] = data | (isCaps ? CAPS_MASK : 0);
        hData[0] = GET(TypingWord[_index - 1]);
        return;
    }
    
    //check standalone w -> ư
    
    if (_index > 0 && CHR(_index-1) == KEY_U && keyWillReverse == KEY_O) {
        insertKey(keyWillReverse, isCaps);
        reverseLastStandaloneChar(keyWillReverse, isCaps);
        return;
    }
    
    if (_index == 0) { //zero char
        insertKey(data, isCaps, false);
        reverseLastStandaloneChar(keyWillReverse, isCaps);
        return;
    } else if (_index == 1) { //1 char
        for (i = 0; i < _standaloneWbad.size(); i++) {
            if (CHR(0) == _standaloneWbad[i]) {
                insertKey(data, isCaps);
                return;
            }
        }
        insertKey(data, isCaps, false);
        reverseLastStandaloneChar(keyWillReverse, isCaps);
        return;
    } else if (_index == 2) {
        for (i = 0; i < _doubleWAllowed.size(); i++) {
            if (CHR(0) == _doubleWAllowed[i][0] && CHR(1) == _doubleWAllowed[i][1]) {
                insertKey(data, isCaps, false);
                reverseLastStandaloneChar(keyWillReverse, isCaps);
                return;
            }
        }
        insertKey(data, isCaps);
        return;
    }
    
    insertKey(data, isCaps);
}

void upperCaseFirstCharacter() {
    if (!(TypingWord[0] & CAPS_MASK)) {
        hCode = vWillProcess;
        hBPC = 0;
        hNCC = 1;
        TypingWord[0] |= CAPS_MASK;
        hData[0] = GET(TypingWord[0]);
        _upperCaseStatus = 0;
        if (vUseMacro)
            hMacroKey[0] |= CAPS_MASK;
    }
}

void handleMainKey(const Uint16& data, const bool& isCaps) {
    //if is Z key, remove mark
    if (IS_KEY_Z(data)) {
        removeMark();
        if (!isChanged) {
            insertKey(data, isCaps);
        }
        return;
    }
    
    if (data == KEY_LEFT_BRACKET) { //standalone key [
        checkForStandaloneChar(data, isCaps, KEY_O);
        return;
    }
    
    if (data == KEY_RIGHT_BRACKET) { //standalone key }
        checkForStandaloneChar(data, isCaps, KEY_U);
        return;
    }
    
    //if is D key
    if (IS_KEY_D(data)) {
        isCorect = false;
        isChanged = false;
        k = _index;
        for (i = 0; i < _consonantD.size(); i++) {
            if (_index < _consonantD[i].size())
                continue;
            isCorect = true;
            checkCorrectVowel(_consonantD, i, k, data);
            
            //allow d after consonant
            if (!isCorect && _index - 2 >= 0 && CHR(_index-1) == KEY_D && IS_CONSONANT(CHR(_index-2))) {
                isCorect = true;
            }
            if (isCorect) {
                isChanged = true;
                insertD(data, isCaps);
                break;
            }
        }
    
        if (!isChanged) {
            insertKey(data, isCaps);
        }
        return;
    }
    
    //if is mark key
    if (IS_MARK_KEY(data)) {
        for (auto& vowelEntry : _vowelForMark) {
            vector<vector<Uint16>>& charset = vowelEntry.second;
            isCorect = false;
            isChanged = false;
            k = _index;
            for (l = 0; l < charset.size(); l++) {
                if (_index < charset[l].size())
                    continue;
                isCorect = true;
                checkCorrectVowel(charset, l, k, data);

                if (isCorect) {
                    isChanged = true;
                    if (IS_KEY_S(data))
                        insertMark(MARK1_MASK);
                    else if (IS_KEY_F(data))
                        insertMark(MARK2_MASK);
                    else if (IS_KEY_R(data))
                        insertMark(MARK3_MASK);
                    else if (IS_KEY_X(data))
                        insertMark(MARK4_MASK);
                    else if (IS_KEY_J(data))
                        insertMark(MARK5_MASK);
                    break;
                }
            }

            if (isCorect) {
                break;
            }
        }

        if (!isChanged) {
            insertKey(data, isCaps);
        }

        return;
    }
    
    //check Vowel
    if (vInputType == vVNI) {
        for (i = _index-1; i >= 0; i--) {
            if (CHR(i) == KEY_O || CHR(i) == KEY_A || CHR(i) == KEY_E) {
                VEI = i;
                break;
            }
        }
    }
    
    keyForAEO = ((vInputType != vVNI) ? data : ((data == KEY_7 || data == KEY_8 ? KEY_W : (data == KEY_6 ? TypingWord[VEI] : data))));
    vector<vector<Uint16>>& charset = _vowel[keyForAEO];
    isCorect = false;
    isChanged = false;
    k = _index;
    for (i = 0; i < charset.size(); i++) {
        if (_index < charset[i].size())
            continue;
        isCorect = true;
        checkCorrectVowel(charset, i, k, data);
        
        if (isCorect) {
            isChanged = true;
            if (IS_KEY_DOUBLE(data)) {
                insertAOE(keyForAEO, isCaps);
            } else if (IS_KEY_W(data)) {
                if (vInputType == vVNI) {
                    for (j = _index-1; j >= 0; j--) {
                        if (CHR(j) == KEY_O || CHR(j) == KEY_U ||CHR(j) == KEY_A || CHR(j) == KEY_E) {
                            VEI = j;
                            break;
                        }
                    }
                    if ((data == KEY_7 && CHR(VEI) == KEY_A && (VEI-1>=0 ? CHR(VEI-1) != KEY_U : true)) || (data == KEY_8 && (CHR(VEI) == KEY_O || CHR(VEI) == KEY_U))) {
                        //key can't be applied here ("o8", "a7"): it is typed as a normal character, so it must
                        //be stored in the word too, otherwise next keys compute the wrong backspace count
                        isChanged = false;
                        break;
                    }
                }
                insertW(keyForAEO, isCaps);
            }
            break;
        }
    }
    
    if (!isChanged) {
        if (data == KEY_W && vInputType != vSimpleTelex1) {
            checkForStandaloneChar(data, isCaps, KEY_U);
        } else {
            insertKey(data, isCaps);
        }
    }
}

void handleQuickTelex(const Uint16& data, const bool& isCaps) {
    hCode = vWillProcess;
    hBPC = 1;
    hNCC = 2;
    hData[1] = _quickTelex[data][0] | (isCaps ? CAPS_MASK : 0);
    hData[0] = _quickTelex[data][1] | (isCaps ? CAPS_MASK : 0);
    insertKey(_quickTelex[data][1], isCaps, false);
}

bool checkRestoreIfWrongSpelling(const int& handleCode) {
    for (ii = 0; ii < _index; ii++) {
        if (!IS_CONSONANT(CHR(ii)) &&
            (TypingWord[ii] & MARK_MASK || TypingWord[ii] & TONE_MASK || TypingWord[ii] & TONEW_MASK)) {
            
            hCode = handleCode;
            hBPC = _index;
            hNCC = _stateIndex;
            for (i = 0; i < _stateIndex; i++) {
                TypingWord[i] = KeyStates[i];
                hData[_stateIndex - 1 - i] = TypingWord[i];
            }
            _index = _stateIndex;
            return true;
        }
    }
    return false;
}

void vTempOffSpellChecking() {
    if (_useSpellCheckingBefore) {
        vCheckSpelling = vCheckSpelling ? 0 : 1;
    }
}

void vSetCheckSpelling() {
    _useSpellCheckingBefore = vCheckSpelling;
}

void vTempOffEngine(const bool& off) {
    _willTempOffEngine = off;
}

static inline bool isLetterKeyCode(const Uint16& key) {
    return key >= KEY_A && key <= KEY_Z;
}

static inline bool isDigitKeyCode(const Uint16& key) {
    return key >= KEY_0 && key <= KEY_9;
}

//nearest vowel of the word (from the end) among the given keys, 0: none
static Uint16 nearestVowelOf(const Uint16& v1, const Uint16& v2, const Uint16& v3) {
    for (int n = _index - 1; n >= 0; n--) {
        Uint16 c = CHR(n);
        if (c == v1 || c == v2 || c == v3) return c;
    }
    return 0;
}

static bool wordHasVowel() {
    for (int n = 0; n < _index; n++) {
        Uint16 c = CHR(n);
        if (c == KEY_A || c == KEY_E || c == KEY_I || c == KEY_O || c == KEY_U || c == KEY_Y) return true;
    }
    return false;
}

static bool wordHasMark() {
    for (int n = 0; n < _index; n++)
        if (TypingWord[n] & MARK_MASK) return true;
    return false;
}

//typed key -> VNI key of its action (VIQR / custom input type)
static void translateInputKey(Uint16& data, Uint8& capsStatus) {
    const int* keys = (vInputType == vVIQR) ? vCustomInputPresets[2] : vCustomInputKeys;
    bool letter = isLetterKeyCode(data);
    bool shift = capsStatus == 1;
    int action = -1;
    for (int a = 0; a < CUSTOM_INPUT_ACTION_COUNT; a++) {
        int k = keys[a];
        if (k == 0 || (k & 0xFF) != data) continue;
        if (!letter && ((k & CUSTOM_INPUT_SHIFT) != 0) != shift) continue;
        action = a;
        break;
    }
    Uint16 vniKey = 0;
    //a symbol is a mark only in a word with a vowel and no mark yet ("." after "nh" or "học" ends the sentence)
    if (action >= 0 && _index > 0 && !tempDisableKey && (letter || action == 10 || wordHasVowel()) &&
        (letter || action > 4 || !wordHasMark())) {
        vniKey = _actionVniKey[action];
        if (action == 9) { //horn or breve: by the vowel
            Uint16 v = nearestVowelOf(KEY_A, KEY_O, KEY_U);
            vniKey = (v == KEY_A) ? KEY_8 : (v != 0 ? KEY_7 : 0);
        } else if (action >= 11) { //circumflex of one vowel
            Uint16 want = (action == 11) ? KEY_A : (action == 12 ? KEY_E : KEY_O);
            if (nearestVowelOf(KEY_A, KEY_E, KEY_O) != want) vniKey = 0;
        }
    }
    if (vniKey != 0) {
        _vniKeyOrigin[vniKey - KEY_0] = data | (!letter && shift ? CUSTOM_INPUT_SHIFT : 0);
        if (letter) {
            if (capsStatus == 1) capsStatus = 2; //caps kept, but "Shift + digit" is not a word break here
        } else {
            capsStatus = 0;
        }
        data = vniKey;
        return;
    }
    if (isDigitKeyCode(data) && !shift && _index > 0)
        data |= LITERAL_DIGIT_FLAG; //a normal character, not a VNI key
}

//VNI key (or literal digit) given back by the engine -> typed key
static Uint32 untranslateInputKey(const Uint32& value) {
    if (value & CHAR_CODE_MASK)
        return value;
    Uint16 code = (Uint16)(value & CHAR_MASK);
    Uint32 caps = value & CAPS_MASK;
    Uint32 others = value & ~(Uint32)(CHAR_MASK | CAPS_MASK);
    if ((code & LITERAL_DIGIT_FLAG) && (code & ~(LITERAL_DIGIT_FLAG | 0xFF)) == 0 && isDigitKeyCode(code & 0xFF))
        return others | (code & 0xFF) | caps;
    if (isDigitKeyCode(code)) {
        int origin = _vniKeyOrigin[code - KEY_0];
        if (origin == 0)
            return value;
        Uint16 key = (Uint16)(origin & 0xFF);
        if (isLetterKeyCode(key))
            return others | key | caps;
        return others | key | ((origin & CUSTOM_INPUT_SHIFT) ? CAPS_MASK : 0);
    }
    return value;
}

static inline Uint32 macroKeyOf(const Uint32& value) {
    return _translatingInput ? untranslateInputKey(value) : value;
}

static void untranslateOutput() {
    for (int n = 0; n < hNCC && n < MAX_BUFF; n++)
        hData[n] = untranslateInputKey(hData[n]);
}

bool vRestoreWord() {
    if (_index == 0 || _stateIndex == 0)
        return false;
    bool changed = _stateIndex != _index;
    for (ii = 0; ii < _index && !changed; ii++) {
        if ((TypingWord[ii] & (MARK_MASK | TONE_MASK | TONEW_MASK)) || (TypingWord[ii] & CHAR_MASK) != (KeyStates[ii] & CHAR_MASK))
            changed = true;
    }
    if (!changed)
        return false;
    hCode = vWillProcess;
    hExt = 0;
    hBPC = _index;
    hNCC = _stateIndex;
    for (i = 0; i < _stateIndex; i++) {
        TypingWord[i] = KeyStates[i];
        hData[_stateIndex - 1 - i] = KeyStates[i];
    }
    _index = _stateIndex;
    tempDisableKey = true; //the next keys of this word stay as typed
    if (isTranslatedInputType(vInputType))
        untranslateOutput();
    return true;
}

bool checkQuickConsonant() {
    if (_index <= 1) return false;
    l = 0;
    if (_index > 0) {
        if (vQuickStartConsonant && _quickStartConsonant.find(CHR(0)) != _quickStartConsonant.end()) {
            hCode = vRestore;
            hBPC = _index;
            hNCC = _index + 1;
            if (_index < MAX_BUFF-1)
                _index++;
            //right shift
            for (i = _index-1; i >= 2; i--) {
                TypingWord[i] = TypingWord[i-1];
            }
            TypingWord[1] = _quickStartConsonant[CHR(0)][1] | ((TypingWord[0] & CAPS_MASK) && (TypingWord[2] & CAPS_MASK) ? CAPS_MASK : 0);
            TypingWord[0] = _quickStartConsonant[CHR(0)][0] | (TypingWord[0] & CAPS_MASK ? CAPS_MASK : 0);
            l = 1;;
        }
        if (vQuickEndConsonant &&
            (_index-2 >= 0 && !IS_CONSONANT(CHR(_index-2))) &&
            _quickEndConsonant.find(CHR(_index-1)) != _quickEndConsonant.end() &&
            !((CHR(_index-1) == KEY_K || CHR(_index-1) == KEY_H) && !canQuickEndToCHNH(TypingWord[_index-2]))) { //"ăk" stays "ăk" (Đắk Lắk): "ăch" doesn't exist
            hCode = vRestore;
            if (l == 1) {
                hNCC++;
            } else {
                hBPC = 1;
                hNCC = 2;
            }
            if (_index < MAX_BUFF-1)
                _index++;
            TypingWord[_index-1] = _quickEndConsonant[CHR(_index-2)][1] | (TypingWord[_index-2] & CAPS_MASK ? CAPS_MASK : 0);
            TypingWord[_index-2] = _quickEndConsonant[CHR(_index-2)][0] | (TypingWord[_index-2] & CAPS_MASK ? CAPS_MASK : 0);
            
            l = 1;
        }
        if (l == 1) {
            _hasHandleQuickConsonant = true;
            for (i = _index - 1; i >= 0; i--) {
                hData[_index - 1 - i] = GET(TypingWord[i]);
            }
            return true;
        }
    }
    return false;
}
/*==========================================================================================================*/

void vEnglishMode(const vKeyEventState& state, const Uint16& data, const bool& isCaps, const bool& otherControlKey) {
    hCode = vDoNothing;
    if (state == vKeyEventState::MouseDown || (otherControlKey && !isCaps)) {
        hMacroKey.clear();
        _willTempOffEngine = false;
    } else if (data == KEY_SPACE) {
        if (!_hasHandledMacro && findMacro(hMacroKey, hMacroData)) {
            hCode = vReplaceMaro;
            hBPC = (Byte)hMacroKey.size();
        }
        hMacroKey.clear();
        _willTempOffEngine = false;
    } else if (data == KEY_DELETE) {
        if (hMacroKey.size() > 0) {
            hMacroKey.pop_back();
        } else {
            _willTempOffEngine = false;
        }
    } else {
        if (isWordBreak(vKeyEvent::Keyboard, state, data) &&
            std::find(_charKeyCode.begin(), _charKeyCode.end(), data) == _charKeyCode.end()) {
            hMacroKey.clear();
            _willTempOffEngine = false;
        } else {
            if (!_willTempOffEngine)
                hMacroKey.push_back(macroKeyOf(data | (isCaps ? CAPS_MASK : 0)));
        }
    }
}

static void keyHandleEvent(const vKeyEvent& event,
                           const vKeyEventState& state,
                           const Uint16& data,
                           const Uint8& capsStatus,
                           const bool& otherControlKey) {
    _isCaps = (capsStatus == 1 || //shift
               capsStatus == 2); //caps lock
    if ((IS_NUMBER_KEY(data) && capsStatus == 1)
        || otherControlKey || isWordBreak(event, state, data) || (_index == 0 && IS_NUMBER_KEY(data))) {
        hCode = vDoNothing;
        hBPC = 0;
        hNCC = 0;
        hExt = 1; //word break
        
        //check macro feature
        if (vUseMacro && isMacroBreakCode(data) && !_hasHandledMacro && findMacro(hMacroKey, hMacroData)) {
            hCode = vReplaceMaro;
            hBPC = (Byte)hMacroKey.size();
            _hasHandledMacro = true;
        } else if ((vQuickStartConsonant || vQuickEndConsonant) && !tempDisableKey && isMacroBreakCode(data)) {
            checkQuickConsonant();
        } else if (vRestoreIfWrongSpelling && isWordBreak(event, state, data)) { //restore key if wrong spelling with break-key
            if (!tempDisableKey && vCheckSpelling) {
                checkSpelling(true); //force check spelling
            }
            if (tempDisableKey && !checkRestoreIfWrongSpelling(vRestoreAndStartNewSession)) {
                hCode = vDoNothing;
            }
        }
        
        _isCharKeyCode = state == KeyDown && std::find(_charKeyCode.begin(), _charKeyCode.end(), data) != _charKeyCode.end();
        if (!_isCharKeyCode) { //clear all line cache
            _specialChar.clear();
            _typingStates.clear();
            _spaceCount = 0; //(click, Ctrl + key...) the spaces typed before may not be before the cursor
        } else { //check and save current word
            if (_spaceCount > 0) {
                saveWord(KEY_SPACE, _spaceCount);
                _spaceCount = 0;
            } else {
                saveWord();
            }
            _specialChar.push_back(data | (_isCaps ? CAPS_MASK : 0));
            hExt = 3;//normal word
        }
        
        if (hCode == vDoNothing) {
            startNewSession();
            vCheckSpelling = _useSpellCheckingBefore;
            _willTempOffEngine = false;
        } else if (hCode == vReplaceMaro || _hasHandleQuickConsonant) {
            _index = 0;
        }
        
        //insert key for macro function
        if (vUseMacro) {
            if (_isCharKeyCode) {
                hMacroKey.push_back(macroKeyOf(data | (_isCaps ? CAPS_MASK : 0)));
            } else {
                hMacroKey.clear();
            }
        }
        
        if (vUpperCaseFirstChar) {
            if (data == KEY_DOT)
                _upperCaseStatus = 1;
            else if (data == KEY_ENTER || data == KEY_RETURN)
                _upperCaseStatus = 2;
            else
                _upperCaseStatus = 0;
        }
    } else if (data == KEY_SPACE) {
        if (!tempDisableKey && vCheckSpelling) {
            checkSpelling(true); //force check spelling
        }
        if (vUseMacro && !_hasHandledMacro && findMacro(hMacroKey, hMacroData)) { //macro
            hCode = vReplaceMaro;
            hBPC = (Byte)hMacroKey.size();
            _spaceCount++;
            _hasHandledMacro = true;
        } else if ((vQuickStartConsonant || vQuickEndConsonant) && !tempDisableKey && checkQuickConsonant()) {
            _spaceCount++;
        } else if (vRestoreIfWrongSpelling && tempDisableKey && !_hasHandledMacro) { //restore key if wrong spelling
            if (!checkRestoreIfWrongSpelling(vRestore)) {
                hCode = vDoNothing;
            }
            _spaceCount++;
        } else { //do nothing with SPACE KEY
            hCode = vDoNothing;
            _spaceCount++;
        }
        if (vUseMacro) {
            hMacroKey.clear();
        }
        if (vUpperCaseFirstChar && _upperCaseStatus == 1) {
            _upperCaseStatus = 2;
        }
        //save word
        if (_spaceCount == 1) {
            if (_specialChar.size() > 0) {
                saveSpecialChar();
            } else {
                saveWord();
            }
        }
        vCheckSpelling = _useSpellCheckingBefore;
        _willTempOffEngine = false;
    } else if (data == KEY_DELETE) {
        hCode = vDoNothing;
        hExt = 2; //delete
        if (_specialChar.size() > 0) {
            _specialChar.pop_back();
            if (_specialChar.size() == 0) {
                restoreLastTypingState();
            }
        } else if (_spaceCount > 0) { //previous char is space
            _spaceCount--;
            if (_spaceCount == 0) { //restore word
                restoreLastTypingState();
            }
        } else {
            if (_index > 0){
                _index--;
                if (_longWordHelper.size() > 0) {
                    //right shift
                    for (i = MAX_BUFF - 1; i > 0; i--) {
                        TypingWord[i] = TypingWord[i-1];
                    }
                    TypingWord[0] = _longWordHelper.back();
                    _longWordHelper.pop_back();
                    _index++;
                }
                if (tempDisableKey && _tempDisableIndex > 0 && _index < _tempDisableIndex) {
                    //the key typed by the restore is deleted ("Ha3" -> "Ha"): marks work again
                    tempDisableKey = false;
                    _tempDisableIndex = -1;
                }
                if (vCheckSpelling)
                    checkSpelling();
            }
            if (vUseMacro && hMacroKey.size() > 0) {
                hMacroKey.pop_back();
            }
            
            hBPC = 0;
            hNCC = 0;
            hExt = 2; //delete key
            if (_index == 0) {
                startNewSession();
                _specialChar.clear();
                restoreLastTypingState();
            } else { //August 23rd continue check grammar
                checkGrammar(1);
            }
        }
        //saved key strokes must match the word on screen
        syncKeyStatesWithWord();
        //"upper case first char": only if a dot (+ spaces) is still right before the cursor
        if (vUpperCaseFirstChar && _spaceCount == 0) {
            if (_specialChar.size() > 0 && _specialChar.back() == KEY_DOT)
                _upperCaseStatus = 1;
            else
                _upperCaseStatus = 0;
        }
    } else { //START AND CHECK KEY
        if (_willTempOffEngine) {
            hCode = vDoNothing;
            hExt = 3;
            return;
        }
        if (_spaceCount > 0) {
            hBPC = 0;
            hNCC = 0;
            hExt = 0;
            startNewSession();
            //continute save space
            saveWord(KEY_SPACE, _spaceCount);
            _spaceCount = 0;
        } else if (_specialChar.size() > 0) {
            saveSpecialChar();
        }

        insertState(data, _isCaps); //save state
        _standaloneInserted = false;
        
        if (!IS_SPECIALKEY(data) || tempDisableKey || !isMarkKeyPositionValid(data)) { //do nothing
            if (vQuickTelex && IS_QUICK_TELEX_KEY(data)) {
                handleQuickTelex(data, _isCaps);
                return;
            } else {
                hCode = vDoNothing;
                hBPC = 0;
                hNCC = 0;
                hExt = 3; //normal key
                insertKey(data, _isCaps);
            }
        } else { //check and update key
            //restore state
            hCode = vDoNothing;
            hExt = 3; //normal key
            //a mark or a shape that makes a word that can't be Vietnamese is not added, the key is typed as it is
            //(like EVKey: "đao" + 6 -> "đao6", was "đaô"; "tíue" + 2 -> "tíue2"). "d", "z", brackets: not checked
            bool checkResult = !IS_KEY_D(data) && !IS_KEY_Z(data) && data != KEY_LEFT_BRACKET && data != KEY_RIGHT_BRACKET;
            static Uint32 savedWord[MAX_BUFF];
            Byte savedIndex = _index;
            bool savedTempDisable = tempDisableKey;
            if (checkResult)
                memcpy(savedWord, TypingWord, sizeof(savedWord));
            handleMainKey(data, _isCaps);
            if (checkResult && hCode == vWillProcess && _index == savedIndex && _longWordHelper.empty() && !wordVowelsCanBeVietnamese()) {
                memcpy(TypingWord, savedWord, sizeof(savedWord));
                tempDisableKey = savedTempDisable;
                hCode = vDoNothing;
                hBPC = 0;
                hNCC = 0;
                hExt = 3;
                insertKey(data, _isCaps);
            }
        }

        if (!vFreeMark && !IS_KEY_D(data)) {
            //the new character isn't on the screen yet: one Backspace less ("ì" + "w" -> "iừ": 1 Backspace, not 2,
            //before the character before the word was deleted too)
            if (hCode == vDoNothing || _standaloneInserted) {
                checkGrammar(-1);
            } else {
                checkGrammar(0);
            }
        }
        
        if (hCode == vRestore) {
            insertKey(data, _isCaps);
            _stateIndex--;
            if (tempDisableKey)
                _tempDisableIndex = _index;
        }
        
        //insert or replace key for macro feature
        if (vUseMacro) {
            if (hCode == vDoNothing) {
                hMacroKey.push_back(macroKeyOf(data | (_isCaps ? CAPS_MASK : 0)));
            } else if (hCode == vWillProcess || hCode == vRestore) {
                for (i = 0; i < hBPC; i++) {
                    if (hMacroKey.size() > 0) {
                        hMacroKey.pop_back();
                    }
                }
                for (i = _index - hBPC; i < hNCC + (_index - hBPC); i++) {
                    hMacroKey.push_back(macroKeyOf(TypingWord[i]));
                }
            }
        }
        
        if (vUpperCaseFirstChar) {
            if (_index == 1 && _upperCaseStatus == 2) {
                upperCaseFirstCharacter();
            }
            _upperCaseStatus = 0;
        }
        
        //case [ ]
        if (IS_BRACKET_KEY(data) && (( IS_BRACKET_KEY((Uint16)hData[0])) || vInputType == vSimpleTelex1 || vInputType == vSimpleTelex2)) {
            if (_index - (hCode == vWillProcess ? hBPC : 0) > 0) {
                _index--;
                saveWord();
            }
            _index = 0;
            tempDisableKey = false;
            _stateIndex = 0;
            hExt = 3;
            _specialChar.push_back(data | (_isCaps ? CAPS_MASK : 0));
        }
    }
    
    //Debug
    //cout<<"index "<<(int)_index<< ", stateIndex "<<(int)_stateIndex<<", word "<<_typingStates.size()<<", long word "<<_longWordHelper.size()<< endl;
    //cout<<"backspace "<<(int)hBPC<<endl;
    //cout<<"new char "<<(int)hNCC<<endl<<endl;
}

void vKeyHandleEvent(const vKeyEvent& event,
                     const vKeyEventState& state,
                     const Uint16& data,
                     const Uint8& capsStatus,
                     const bool& otherControlKey) {
    if (!isTranslatedInputType(vInputType)) {
        keyHandleEvent(event, state, data, capsStatus, otherControlKey);
        return;
    }
    //VIQR / custom: the engine works as VNI with translated keys
    Uint16 key = data;
    Uint8 caps = capsStatus;
    if (event == vKeyEvent::Keyboard && state == vKeyEventState::KeyDown && !otherControlKey)
        translateInputKey(key, caps);
    int inputType = vInputType;
    vInputType = vVNI;
    _translatingInput = true;
    keyHandleEvent(event, state, key, caps, otherControlKey);
    _translatingInput = false;
    vInputType = inputType;
    untranslateOutput();
}

/*----------------------------------------------------------------------------------------------------------
 Edit a word after moving the cursor: load the word before the cursor (read from the application) as the
 current word, then the next key changes it like a word being typed.
 ----------------------------------------------------------------------------------------------------------*/
static map<Uint16, Uint32> _unicodeToKeyData; //Unicode character -> engine data (key | caps | tone | mark)

static void buildUnicodeToKeyData() {
    if (!_unicodeToKeyData.empty())
        return;
    static const Uint16 letters[] = {
        KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
        KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z
    };
    static const Uint32 tones[] = { 0, TONE_MASK, TONEW_MASK };
    static const Uint32 marks[] = { 0, MARK1_MASK, MARK2_MASK, MARK3_MASK, MARK4_MASK, MARK5_MASK };
    int savedCodeTable = vCodeTable;
    vCodeTable = 0; //Unicode
    for (Uint16 letter : letters) {
        for (Uint32 caps : { (Uint32)0, (Uint32)CAPS_MASK }) {
            bool vowel = letter == KEY_A || letter == KEY_E || letter == KEY_I || letter == KEY_O || letter == KEY_U || letter == KEY_Y;
            for (Uint32 tone : tones) {
                //only real Vietnamese forms: â ê ô đ / ă ơ ư, marks on vowels
                if (tone == TONE_MASK && !(letter == KEY_A || letter == KEY_E || letter == KEY_O || letter == KEY_D)) continue;
                if (tone == TONEW_MASK && !(letter == KEY_A || letter == KEY_O || letter == KEY_U)) continue;
                for (Uint32 mark : marks) {
                    if (mark && !vowel) continue;
                    Uint32 data = letter | caps | tone | mark;
                    Uint32 code = getCharacterCode(data);
                    Uint16 ch;
                    if (code & CHAR_CODE_MASK) {
                        ch = (Uint16)code;
                    } else {
                        if (tone || mark) continue; //this letter has no such form
                        ch = keyCodeToCharacter(data);
                    }
                    if (ch != 0 && _unicodeToKeyData.find(ch) == _unicodeToKeyData.end())
                        _unicodeToKeyData[ch] = data;
                }
            }
        }
    }
    vCodeTable = savedCodeTable;
}

bool vLoadWordBeforeCursor(const wchar_t* text, const int& length) {
    if (vCodeTable != 0 || length <= 0 || length > 10 || _index != 0 || _spaceCount > 0 || _specialChar.size() > 0)
        return false;
    buildUnicodeToKeyData();
    Uint32 word[MAX_BUFF];
    for (int c = 0; c < length; c++) {
        auto it = _unicodeToKeyData.find((Uint16)text[c]);
        if (it == _unicodeToKeyData.end())
            return false;
        word[c] = it->second;
    }
    startNewSession();
    for (int c = 0; c < length; c++) {
        TypingWord[c] = word[c];
    }
    _index = (Byte)length;
    syncKeyStatesWithWord();
    if (vCheckSpelling)
        checkSpelling();
    return true;
}
