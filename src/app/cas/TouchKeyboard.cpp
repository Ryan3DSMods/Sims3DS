/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
 * If a copy of the MPL was not distributed with this file, You can obtain one at
 * http://mozilla.org/MPL/2.0/.
 */
// sims — the on-screen keyboard (see TouchKeyboard.h). ADDED(sims).
#include "app/cas/TouchKeyboard.h"
#include "app/Font.h"
#include "app/Language.h"
#include "app/Theme.h"

namespace simapp { namespace cas {

static const int Pages = 3, Rows = 4;
// Latin-1. The letters, the accented letters and the signs.
static const char* const Layout[Pages][Rows] = {
    { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-" },
    { "\xE1\xE0\xE2\xE4\xE3\xE5\xE6\xE7\xF1\xDF", "\xE9\xE8\xEA\xEB\xED\xEC\xEE\xEF\xFD\xFF", "\xF3\xF2\xF4\xF6\xF5\xF8\xFA\xF9\xFB\xFC", "\xF0\xFE,.-'!?\"&" },
    { "1234567890", "!?.,:;'\"-_", "()[]/\\+=*#", "@&%$<>~^|`" },
};

static bool IsLower(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c != 0xF7 && c != 0xFF); }

TouchKeyboard::TouchKeyboard(const CASTextRequest& req) : Text(req.Initial), _Req(req) { AutoShift(); }

void TouchKeyboard::AutoShift() {
    if (Text.empty()) _Shift = true;
    else if (_Req.Multiline) _Shift = Text.size() >= 2 && Text.back() == ' ' && (Text[Text.size() - 2] == '.' || Text[Text.size() - 2] == '!' || Text[Text.size() - 2] == '?');
    else _Shift = Text.back() == ' ';
}

bool TouchKeyboard::Valid() const { return _Req.AllowEmpty || Text.find_first_not_of(" ") != std::string::npos; }

template <typename F> void TouchKeyboard::Keys(F f) const {
    for (int r = 0; r < Rows; r++)
        for (int i = 0; i < 10; i++) f(Rect(5 + i * 31, 60 + r * 29, 30, 28), KeyChar + (unsigned char)Layout[_Page][r][i]);
    f(Rect(5, 176, 46, 28), (int)KeyShift);
    f(Rect(52, 176, 46, 28), (int)KeyPage);
    f(Rect(99, 176, 153, 28), (int)KeySpace);
    f(Rect(253, 176, 61, 28), (int)KeyBack);
    f(Rect(5, 208, 100, 28), (int)KeyCancel);
    f(Rect(214, 208, 100, 28), (int)KeyOk);
}

int TouchKeyboard::KeyAt(int x, int y) const {
    int hit = KeyNone;
    Keys([&](const Rect& r, int k) { if (Rect(r.X, r.Y, r.W + 1, r.H + 1).Contains(x, y)) hit = k; });
    return hit;
}

TouchKeyboard::Result TouchKeyboard::Press(int key) {
    Changed = true;
    if (key >= KeyChar || key == KeySpace) {
        if ((int)Text.size() >= _Req.MaxLength) return Result::Open;
        unsigned char c = key == KeySpace ? ' ' : (unsigned char)(key - KeyChar);
        if (_Shift && IsLower(c) && c != 0xDF) c = (unsigned char)(c - 0x20);
        Text += (char)c;
        AutoShift();
    } else if (key == KeyBack) {
        if (!Text.empty()) { Text.pop_back(); AutoShift(); }
    } else if (key == KeyShift) _Shift = !_Shift;
    else if (key == KeyPage) _Page = (_Page + 1) % Pages;
    else if (key == KeyCancel) return Result::Cancel;
    else if (key == KeyOk && Valid()) return Result::Ok;
    return Result::Open;
}

TouchKeyboard::Result TouchKeyboard::Update(const AppInput& in, double dtMs) {
    if (in.Down & BTN_START) return Press(KeyOk);
    if (in.Down & BTN_SELECT) return Press(KeyCancel);
    if (in.Down & BTN_B) return Press(KeyBack);
    if (in.Down & (BTN_L | BTN_R)) return Press(KeyShift);
    if (in.TouchDown) { // letters react to the touch itself; Cancel and OK to the release, so nothing under them is hit
        _Pressed = KeyAt(in.TouchX, in.TouchY);
        _HeldMs = 0;
        Changed = true;
        if (_Pressed != KeyCancel && _Pressed != KeyOk && _Pressed != KeyNone) return Press(_Pressed);
    } else if (in.Touching && _Pressed == KeyBack) { // held: keeps deleting
        _HeldMs += dtMs;
        if (_HeldMs > 450) { _HeldMs -= 80; return Press(KeyBack); }
    }
    if (in.TouchUp) {
        int k = _Pressed;
        _Pressed = KeyNone;
        Changed = true;
        if ((k == KeyCancel || k == KeyOk) && KeyAt(in.TouchX, in.TouchY) == k) return Press(k);
    }
    return Result::Open;
}

void TouchKeyboard::Draw(Canvas& c) {
    Changed = false;
    c.GradientV(0, 0, c.Width, c.Height, RGBA(10, 30, 110), RGBA(0, 8, 50));
    DrawText(c, FontId::Small, 7, 3, Ellipsize(FontId::Small, _Req.Hint, 250), RGBA(170, 190, 235));
    std::string left = std::to_string(Text.size()) + "/" + std::to_string(_Req.MaxLength);
    DrawText(c, FontId::Small, 313 - TextWidth(FontId::Small, left), 3, left, RGBA(130, 150, 200));
    Rect box(5, 18, 309, 38);
    c.FillRoundRect(box, 4, RGBA(0, 0, 57));
    c.StrokeRoundRect(box.X, box.Y, box.W, box.H, 4, RGBA(90, 120, 200));
    if (_Req.Multiline) { // the last two lines
        auto lines = WrapText(FontId::Small, Text + "_", box.W - 14);
        size_t from = lines.size() > 2 ? lines.size() - 2 : 0;
        for (size_t i = from; i < lines.size(); i++) DrawText(c, FontId::Small, box.X + 7, box.Y + 4 + (int)(i - from) * 15, lines[i], theme::TextBright);
    } else { // the end of the text stays in view
        std::string s = Text + "_";
        while (s.size() > 1 && TextWidth(FontId::Bold, s) > box.W - 14) s.erase(0, 1);
        DrawText(c, FontId::Bold, box.X + 7, box.Y + 11, s, theme::TextBright);
    }
    Keys([&](const Rect& r, int k) {
        bool down = _Pressed == k, lit = k == KeyShift && _Shift, off = k == KeyOk && !Valid();
        uint32_t fill = down ? RGBA(150, 200, 255) : lit ? RGBA(0, 130, 190) : k >= KeyChar || k == KeySpace ? RGBA(34, 62, 150) : RGBA(18, 38, 104);
        if (k == KeyOk && !down && !off) fill = RGBA(0, 120, 180);
        c.FillRoundRect(r, 4, fill);
        std::string s;
        if (k >= KeyChar) { unsigned char ch = (unsigned char)(k - KeyChar); if (_Shift && IsLower(ch) && ch != 0xDF) ch = (unsigned char)(ch - 0x20); s = std::string(1, (char)ch); }
        else if (k == KeyShift) { // an arrow up
            int x = r.X + r.W / 2, y = r.Y + 7;
            uint32_t col = down ? RGBA(0, 0, 60) : theme::TextBright;
            c.FillTriangle(x, y, x - 7, y + 7, x + 7, y + 7, col);
            c.FillRect(x - 3, y + 7, 7, 7, col);
            return;
        } else if (k == KeyBack) { // an arrow left
            int x = r.X + r.W / 2 - 9, y = r.Y + r.H / 2;
            uint32_t col = down ? RGBA(0, 0, 60) : theme::TextBright;
            c.FillTriangle(x, y, x + 8, y - 7, x + 8, y + 7, col);
            c.FillRect(x + 8, y - 2, 11, 5, col);
            return;
        } else if (k == KeyPage) s = _Page == 0 ? "\xE1\xE9\xF6" : _Page == 1 ? "!?#" : "abc";
        else if (k == KeyCancel) s = Language::Tr("Cancel");
        else if (k == KeyOk) s = "OK";
        DrawTextCentered(c, FontId::Bold, r, Ellipsize(FontId::Bold, s, r.W - 4), down ? RGBA(0, 0, 60) : off ? RGBA(90, 105, 160) : theme::TextBright);
    });
}

}}
