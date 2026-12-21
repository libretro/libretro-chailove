#include <string.h>
#include <stddef.h>
#include "libretro.h"
#define PROJECT_VERSION "2.2.0"

#ifdef __ORBIS__
// The PS4 libc++ calls isascii(), which the PS4 libc lacks. It's defined here,
// rather than in its own file, so the linker always pulls it in.
#include <ctype.h>
#undef isascii
extern "C" int isascii(int c) {
    return (c & ~0x7f) == 0;
}
#endif

void libretro_chailove_pntr_set_error(int error);
#define PNTR_SET_ERROR libretro_chailove_pntr_set_error

#define PNTR_PHYSFS_IMPLEMENTATION
#include "pntr_physfs.h"

// The rest of the pntr configuration is in Makefile.common.
#define PNTR_APP_IMPLEMENTATION
// Room for the string from savestate(). RetroArch keeps one of these for each rewind step.
#define PNTR_APP_SAVE_SIZE 65536
#include "pntr_app.h"

#include "ChaiLove.h"

void libretro_chailove_pntr_set_error(int error) {
    switch (error) {
        case PNTR_ERROR_NONE:
            // No error
            break;
        case PNTR_ERROR_INVALID_ARGS:
            pntr_app_log(PNTR_APP_LOG_ERROR, "[pntr] Invalid args passed");
            break;
        case PNTR_ERROR_NO_MEMORY:
            pntr_app_log(PNTR_APP_LOG_ERROR, "[pntr] No memory available");
            break;
        case PNTR_ERROR_NOT_SUPPORTED:
            pntr_app_log(PNTR_APP_LOG_ERROR, "[pntr] Not supported");
            break;
        case PNTR_ERROR_FAILED_TO_OPEN:
            pntr_app_log(PNTR_APP_LOG_ERROR, "[pntr] Failed to open");
            break;
        case PNTR_ERROR_FAILED_TO_WRITE:
            pntr_app_log(PNTR_APP_LOG_ERROR, "[pntr] Failed to write");
            break;
        default:
            pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[pntr] Unknown error: %d", (int)error);
            break;
    }
}

bool Init(pntr_app* app) {
    retro_environment_t environ_cb = pntr_app_libretro_environ_cb(app);
    if (environ_cb == NULL) {
        pntr_app_log(PNTR_APP_LOG_ERROR, "[ChaiLove] Environment callback not set for Init");
        return false;
    }

    // Initialize PhysFS
    if (PHYSFS_init((const char*)environ_cb) == 0) {
        PHYSFS_ErrorCode code = PHYSFS_getLastErrorCode();
        if (code != PHYSFS_ERR_IS_INITIALIZED) {
            pntr_app_log_ex(PNTR_APP_LOG_ERROR, "PHYSFS_init() failed: %s", PHYSFS_getErrorByCode(code));
            return false;
        }
    }

    // Set up the chailove instance.
    ChaiLove* chailove = ChaiLove::getInstance();
    if (chailove == NULL) {
        PHYSFS_deinit();
        return false;
    }
    chailove->app = app;

    // Load
    std::string argFile = app->argFile == NULL ? "" : app->argFile;
    if (!chailove->load(argFile, app->argFileData, app->argFileDataSize)) {
        ChaiLove::destroy();
        PHYSFS_deinit();
        return false;
    }
    pntr_app_set_userdata(app, (void*)chailove);

    return true;
}

void Event(pntr_app* app, pntr_app_event* event) {
    ChaiLove* chailove = (ChaiLove*)pntr_app_userdata(app);

    switch (event->type) {
        case PNTR_APP_EVENTTYPE_KEY_DOWN:
            chailove->keyboard.eventKeyPressed(event->key);
        break;

        case PNTR_APP_EVENTTYPE_KEY_UP:
            chailove->keyboard.eventKeyReleased(event->key);
        break;

        case PNTR_APP_EVENTTYPE_MOUSE_BUTTON_DOWN:
            chailove->mouse.mousepressed(event->mouseX, event->mouseY, chailove->mouse.getButtonName(event->mouseButton));
        break;

        case PNTR_APP_EVENTTYPE_MOUSE_BUTTON_UP:
            chailove->mouse.mousereleased(event->mouseX, event->mouseY, chailove->mouse.getButtonName(event->mouseButton));
        break;

        case PNTR_APP_EVENTTYPE_MOUSE_MOVE:
            chailove->mouse.mousemoved(event->mouseX, event->mouseY, event->mouseDeltaX, event->mouseDeltaY);
        break;

        case PNTR_APP_EVENTTYPE_MOUSE_WHEEL:
            if (event->mouseWheel != 0 || event->mouseWheelX != 0) {
                chailove->mouse.wheelmoved(event->mouseWheelX, event->mouseWheel);
            }
        break;

        case PNTR_APP_EVENTTYPE_GAMEPAD_BUTTON_DOWN:
            chailove->script->gamepadpressed(chailove->joystick[event->gamepad], chailove->joystick.getButtonName(event->gamepadButton));
            chailove->script->joystickpressed(chailove->joystick[event->gamepad], event->gamepadButton);
        break;

        case PNTR_APP_EVENTTYPE_GAMEPAD_BUTTON_UP:
            chailove->script->gamepadreleased(chailove->joystick[event->gamepad], chailove->joystick.getButtonName(event->gamepadButton));
            chailove->script->joystickreleased(chailove->joystick[event->gamepad], event->gamepadButton);
        break;

        case PNTR_APP_EVENTTYPE_LOAD: {
            // save_size is the saved length, so the state may hold NUL bytes. States from before
            // pntr_app recorded the length are the whole NUL-padded buffer.
            const char* data = reinterpret_cast<const char*>(event->save);
            size_t length = event->save_size;
            if (length == PNTR_APP_SAVE_SIZE) {
                const char* end = reinterpret_cast<const char*>(memchr(data, '\0', length));
                if (end != NULL) {
                    length = end - data;
                }
            }
            std::string loadData(data, length);

            // Finally, load the string.
            chailove->loadstate(loadData);
        }
        break;

        case PNTR_APP_EVENTTYPE_SAVE: {
            // Ask ChaiLove for save data.
            std::string state = chailove->savestate();
            if (state.size() > event->save_size) {
                pntr_app_log(PNTR_APP_LOG_ERROR, "[ChaiLove] savestate() data is too large for the save buffer");
                state.clear();
            }

            // The buffer arrives zeroed, so only copy the state and report its length.
            std::copy(state.begin(), state.end(), reinterpret_cast<char*>(event->save));
            event->save_size = state.size();
        }
        break;

        case PNTR_APP_EVENTTYPE_RESET:
            chailove->reset();
        break;

        case PNTR_APP_EVENTTYPE_CHEAT_RESET:
            chailove->cheatreset();
        break;

        case PNTR_APP_EVENTTYPE_CHEAT: {
            if (event->cheat == NULL) {
                return;
            }

            std::string cheat(event->cheat);
            chailove->cheatset(event->cheatIndex, event->cheatEnabled, cheat);
        }
        break;

        default:
            // PNTR_APP_EVENTTYPE_UNKNOWN
            // PNTR_APP_EVENTTYPE_FILE_DROPPED
        break;
    }
}

bool Update(pntr_app* app, pntr_image* screen) {
    ChaiLove* chailove = (ChaiLove*)pntr_app_userdata(app);
    if (chailove == NULL) {
        return false;
    }
    chailove->screen = screen;

	// Update the game.
	chailove->update();

    if (chailove->event.m_shouldclose) {
        return false;
    }

	// Render the game.
	chailove->draw();

    return true;
}

void Close(pntr_app* app) {
    ChaiLove::destroy();
    PHYSFS_deinit();
}

pntr_app Main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    pntr_app app = { 0 };
    app.width = 800,
    app.height = 600,
    app.title = "ChaiLove",
    app.init = Init,
    app.update = Update,
    app.close = Close,
    app.event = Event,
    app.fps = 0,
    app.extensions = "chai|chailove";
    return app;
}
