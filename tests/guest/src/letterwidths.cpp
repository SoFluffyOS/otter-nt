// The parts of a letter's width: games keep each letter in a texture, and show a piece of the next one where a letter claims to be wider
// than its place.
#include <windows.h>
#include <initializer_list>
#include <stdio.h>
#pragma comment(lib, "gdi32")

int main() {
    HDC dc = CreateCompatibleDC(nullptr);
    for (const wchar_t* name : {L"Tahoma", L"Verdana"}) {
        int over = 0, one = 0, wrong = 0, bare = 0;
        for (int size = 10; size <= 14; ++size) {
            HFONT font = CreateFontW(-size, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, name);
            HGDIOBJ old = SelectObject(dc, font);
            ABC abc[26];
            INT all[26];
            if (!GetCharABCWidthsW(dc, 'a', 'z', abc) || !GetCharWidth32W(dc, 'a', 'z', all)) return 1;
            for (int i = 0; i < 26; ++i) {
                over += abc[i].abcC < 0 || abc[i].abcA < 0;
                one += abc[i].abcC == -1 || abc[i].abcA == -1;
                wrong += abc[i].abcA + static_cast<int>(abc[i].abcB) + abc[i].abcC != all[i];
                bare += abc[i].abcB < 1;
            }
            DeleteObject(SelectObject(dc, old));
        }
        printf("%ls: the parts add up: %s, every letter is there: %s, few reach over the next: %s, none by a pixel only: %s\n", name, wrong ? "no" : "yes",
               bare ? "no" : "yes", over <= 6 ? "yes" : "no", one ? "no" : "yes");
    }
    return 0;
}
