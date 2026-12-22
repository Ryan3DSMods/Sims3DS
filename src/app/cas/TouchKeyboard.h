/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims — ADDED(sims): the game's own on-screen keyboard. The regular 3DS version uses it in place of the system keyboard:
// that is a second program (a library applet) which needs system memory, and there the game has most of it. The loop
// around it (input, showing the picture) is the platform's: see TouchKeyboardLoop in CASTextInput.h and main.cpp.
#pragma once
#include <string>
#include "app/Canvas.h"
#include "app/Input.h"
#include "app/cas/CASTextInput.h"

namespace simapp { namespace cas {

class TouchKeyboard {
public:
    explicit TouchKeyboard(const CASTextRequest& req);
    enum class Result { Open, Ok, Cancel };
    /// One frame. Changed: draw again.
    Result Update(const AppInput& in, double dtMs);
    void Draw(Canvas& bottom);
    bool Changed = true;
    std::string Text; // Latin-1
private:
    enum { KeyShift = 1, KeyPage, KeySpace, KeyBack, KeyCancel, KeyOk, KeyNone = 0, KeyChar = 256 };
    CASTextRequest _Req;
    int _Page = 0, _Pressed = KeyNone;
    bool _Shift = false;
    double _HeldMs = 0;
    template <typename F> void Keys(F f) const; // f(Rect, key code)
    int KeyAt(int x, int y) const;
    Result Press(int key);
    void AutoShift();
    bool Valid() const;
};

}}
