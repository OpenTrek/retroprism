#pragma once
struct SDL_Window;
namespace retro {
// Desktops show a generic entry in the taskbar unless the window carries an icon.
void windowIcon(SDL_Window *window);
}
