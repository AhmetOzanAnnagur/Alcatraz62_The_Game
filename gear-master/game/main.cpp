#include "stdafx.h"
#include "MyGame.h"

#define NOMINMAX			// stdafx.h already defines min and max
#include "SDL_syswm.h"		// access to the game's Windows window

CMyGame game;
CGameApp app;

// Moves the game window to the middle of the screen, excluding the taskbar
void CentreWindow()
{
	SDL_SysWMinfo info;
	SDL_VERSION(&info.version);
	if (!SDL_GetWMInfo(&info))
		return;

	RECT window, screen;
	GetWindowRect(info.window, &window);
	SystemParametersInfo(SPI_GETWORKAREA, 0, &screen, 0);
	int x = screen.left + (screen.right - screen.left - (window.right - window.left)) / 2;
	int y = screen.top + (screen.bottom - screen.top - (window.bottom - window.top)) / 2;
	SetWindowPos(info.window, NULL, max(x, screen.left), max(y, screen.top), 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

int main(int argc, char* argv[])
{
	//app.DebugMemoryLeaks();
	SetProcessDPIAware();	// without this, Windows display scaling (e.g. 125%) enlarges the window and it may not fit the screen
	app.OpenWindow(1280, 768, "Alcatraz '62");
	CentreWindow();
	//app.OpenFullScreen(1280, 768, 24);
	//app.OpenConsole();
	app.SetClearColor(CColor::Black());		// around maps smaller than the window
	app.Run(&game);
	return(0);
}
