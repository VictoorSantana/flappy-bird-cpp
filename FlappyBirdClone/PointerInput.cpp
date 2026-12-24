#include "PointerInput.h"

bool getPointerPress(const SDL_Event& e, int windowW, int windowH, PointerPress& out)
{
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && e.button.which != SDL_TOUCH_MOUSEID) {
        out = { (float)e.button.x, (float)e.button.y };
        return true;
    }
    if (e.type == SDL_FINGERDOWN) {
        out = { e.tfinger.x * windowW, e.tfinger.y * windowH };
        return true;
    }
    return false;
}

bool pointInRect(const PointerPress& p, const SDL_FRect& r)
{
    return p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h;
}
