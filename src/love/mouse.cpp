#include "mouse.h"

#include <string>

#include "Types/Graphics/Point.h"
#include "../ChaiLove.h"

#include "pntr_app.h"

using love::Types::Graphics::Point;
using ::ChaiLove;

namespace love {

bool mouse::load(pntr_app* app) {
	m_app = app;
	return true;
}

float mouse::getX() {
	return pntr_app_mouse_x(m_app);
}

float mouse::getY() {
	return pntr_app_mouse_y(m_app);
}

bool mouse::isDown(int button) {
	if (button < PNTR_APP_MOUSE_BUTTON_FIRST) {
		return false;
	}
	else if (button >= PNTR_APP_MOUSE_BUTTON_LAST) {
		return false;
	}

	return pntr_app_mouse_button_down(m_app, (pntr_app_mouse_button)button);
}
bool mouse::isDown(const std::string& button) {
	// The mouse wheel is not a button; keep the legacy names working.
	if (button == "wheelup" || button == "wu") {
		return pntr_app_mouse_wheel(m_app) > 0;
	} else if (button == "wheeldown" || button == "wd") {
		return pntr_app_mouse_wheel(m_app) < 0;
	}
	return isDown(getButtonKey(button));
}

int mouse::getButtonKey(const std::string& button) {
	if (button == "left" || button == "l") {
		return PNTR_APP_MOUSE_BUTTON_LEFT;
	} else if (button == "right" || button == "r") {
		return PNTR_APP_MOUSE_BUTTON_RIGHT;
	} else if (button == "middle" || button == "m") {
		return PNTR_APP_MOUSE_BUTTON_MIDDLE;
	} else if (button == "x1") {
		return PNTR_APP_MOUSE_BUTTON_X1;
	} else if (button == "x2") {
		return PNTR_APP_MOUSE_BUTTON_X2;
	}

	return -1;
}

std::string mouse::getButtonName(int button) {
	switch (button) {
		case PNTR_APP_MOUSE_BUTTON_LEFT:
			return "l";
		case PNTR_APP_MOUSE_BUTTON_RIGHT:
			return "r";
		case PNTR_APP_MOUSE_BUTTON_MIDDLE:
			return "m";
		case PNTR_APP_MOUSE_BUTTON_X1:
			return "x1";
		case PNTR_APP_MOUSE_BUTTON_X2:
			return "x2";
	}
	return "unknown";
}

void mouse::mousemoved(int x, int y, int dx, int dy) {
	ChaiLove::getInstance()->script->mousemoved(x, y, dx, dy);
}

void mouse::mousepressed(int x, int y, const std::string& button) {
	ChaiLove::getInstance()->script->mousepressed(x, y, button);
}

void mouse::mousereleased(int x, int y, const std::string& button) {
	ChaiLove::getInstance()->script->mousereleased(x, y, button);
}

void mouse::wheelmoved(int x, int y) {
	ChaiLove::getInstance()->script->wheelmoved(x, y);
}

Point mouse::getPosition() {
	return Point(pntr_app_mouse_x(m_app), pntr_app_mouse_y(m_app));
}

}  // namespace love
