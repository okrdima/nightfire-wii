#include <gccore.h>
#include <wiiuse/wpad.h>
#include <grrlib.h>

int main(void) {
    GRRLIB_Init();
    WPAD_Init();

    while (1) {
        WPAD_ScanPads();
        uint32_t pressed = WPAD_ButtonsDown(0);
        if (pressed & WPAD_BUTTON_HOME) {
            break;
        }

        GRRLIB_FillScreen(0x10141CFF);
        GRRLIB_Render();
    }

    GRRLIB_Exit();
    return 0;
}
