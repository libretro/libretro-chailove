#include "script.h"
#include "../ChaiLove.h"
#include <algorithm>

#include "chaiscript/extras/math.hpp"
#include "chaiscript/extras/string_methods.hpp"
using namespace chaiscript;

using ::ChaiLove;
using love::Types::Graphics::Point;
using love::Types::Graphics::Image;
using love::Types::Graphics::Font;
using love::Types::Graphics::Point;
using love::Types::Input::Joystick;
//using love::Types::Graphics::Color;
using love::Types::Input::Joystick;
using love::Types::Config::WindowConfig;
using love::Types::Config::ModuleConfig;
using love::Types::Audio::SoundData;
using love::Types::FileSystem::FileData;
using love::graphics;

namespace love {

std::string script::findModule(const std::string& filename) {
	ChaiLove* app = ChaiLove::getInstance();
	std::string possibilities[5] = {
		filename,
		filename + ".chai",
		// Allow loading lua files as ChaiScript?
		// filename + ".lua",
		// Attempt to load a directory's init.chai, if available.
		filename + "/init.chai"
        // Allow loading .lua files?
		// filename + "/init.lua"
	};
	for (const std::string& possibility : possibilities) {
		// Make sure the file exists and is a file.
		if (app->filesystem.exists(possibility) && app->filesystem.isFile(possibility)) {
			return possibility;
		}
	}
	return "";
}

bool script::loadModule(const std::string& moduleName) {
	ChaiLove* app = ChaiLove::getInstance();

	// Ensure we're loading a valid module name.
	if (moduleName.empty()) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] loadModule was called with an empty moduleName.");
		return false;
	}

	// Store a filename for the module.
	std::string filename = findModule(moduleName);
	if (filename.empty()) {
		pntr_app_log_ex(PNTR_APP_LOG_INFO, "[ChaiLove] [script] Module %s not found.", moduleName.c_str());
		return false;
	}

	// Load the contents of the file.
	std::string contents = app->filesystem.read(filename);

	// Make sure it was not empty.
	if (contents.empty()) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] Module %s was loaded, but empty", filename.c_str());
		return false;
	}

	// Run the script.
	eval(contents, filename);
	return true;
}

bool script::require(const std::string& moduleName) {
	// Find what the cleansed module name is.
	std::string filename = moduleName;
	std::string extension = filename.substr(filename.find_last_of('.') + 1);
	if (filename.find('.') != std::string::npos && (extension == "chai" || extension == "lua")) {
		// Explicit file path, like "my.game.chai": only strip the extension.
		filename.erase(filename.length() - extension.length() - 1);
	} else if (filename.find('/') == std::string::npos) {
		// Module name, like "lib.player": convert dots to slashes.
		filename = replaceString(filename, ".", "/");
	}

	// Ensure we only load the script once.
	if (std::find(m_requiremodules.begin(), m_requiremodules.end(), filename) != m_requiremodules.end()) {
		return true;
	}

	// Attempt to load the module.
	bool loaded = loadModule(filename);
	if (loaded) {
		m_requiremodules.push_back(filename);
	}

	return loaded;
}

chaiscript::Boxed_Value script::eval(const std::string& code, const std::string& filename) {
	// Replace possible problematic tabs, and evaluate the script.
	std::string contents = replaceString(code, "\t", "  ");
	return chai.eval(contents, Exception_Handler(), filename);
}

std::string script::evalString(const std::string& code, const std::string& filename) {
	// Replace possible problematic tabs, and evaluate the script.
	std::string contents = replaceString(code, "\t", "  ");
	return chai.eval<std::string>(contents, Exception_Handler(), filename);
}

void chailove_print(const std::string& message) {
	pntr_app_log(PNTR_APP_LOG_INFO, message.c_str());
}

void chailove_dofile(const std::string& filename) {
	ChaiLove* chailove = ChaiLove::getInstance();
	const std::string& contents = chailove->filesystem.read(filename);
	if (!contents.empty()) {
		chailove->script->eval(contents, filename);
	}
	else {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] dofile() script is empty: %s", filename.c_str());
	}
}

void chailove_error(const std::string& message) {
	pntr_app_log(PNTR_APP_LOG_ERROR, message.c_str());
}

void chailove_error_level(const std::string& message, int level) {
	(void)level;
	pntr_app_log(PNTR_APP_LOG_ERROR, message.c_str());
}

/**
 * Whether the function is only ever defined as a method of a class, like a class's def joystickpressed(button).
 */
bool isOnlyClassMethod(const chaiscript::Boxed_Value& value) {
	Const_Proxy_Function function = chaiscript::boxed_cast<Const_Proxy_Function>(value);
	std::vector<Const_Proxy_Function> functions = {function};
	if (std::dynamic_pointer_cast<const detail::Dispatch_Function>(function)) {
		functions = function->get_contained_functions();
	}
	for (const Const_Proxy_Function& overload : functions) {
		if (!std::dynamic_pointer_cast<const dispatch::detail::Dynamic_Object_Function>(overload)) {
			return false;
		}
	}
	return true;
}

template <typename Function>
void script::find(bool& has, const char* name, Function& function) {
	try {
		chaiscript::Boxed_Value value = chai.eval(name);

		// Class methods share the global function names, but are not the callback.
		if (isOnlyClassMethod(value)) {
			pntr_app_log_ex(PNTR_APP_LOG_INFO, "[ChaiLove] [script] %s() Only found as a class method", name);
			has = false;
			return;
		}

		function = chai.boxed_cast<Function>(value);
	}
	catch (const std::exception& e) {
		pntr_app_log_ex(PNTR_APP_LOG_INFO, "[ChaiLove] [script] %s() %s", name, e.what());
		has = false;
	}
}

/**
 * Describes a value thrown by a script, such as throw("Game over").
 */
std::string describeThrown(const chaiscript::Boxed_Value& value) {
	try {
		return chaiscript::boxed_cast<std::string>(value);
	}
	catch (const chaiscript::exception::bad_boxed_cast&) {
		return "The script threw a value that isn't a string";
	}
}

void script::call(bool& has, const char* name, const std::function<void()>& function) {
	if (!has) {
		return;
	}
	try {
		function();
	}
	catch (const std::exception& e) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] Failed to call %s: %s", name, e.what());
		has = false;
	}
	catch (const chaiscript::Boxed_Value& value) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] Failed to call %s: %s", name, describeThrown(value).c_str());
		has = false;
	}
}

script::script(const std::string& file) {
	ChaiLove* app = ChaiLove::getInstance();

	// Make the script available while conf.chai and main.chai are evaluated.
	app->script = this;

	// Override some of the global Lua functions
	// https://www.lua.org/manual/5.4/manual.html#6.1
	chai.add(fun(&chailove_print), "print");
	chai.add(fun(&chailove_dofile), "dofile");
	chai.add(fun(&chailove_error), "error");
	chai.add(fun(&chailove_error_level), "error");

	// Route ChaiScript's print(x) and puts(x) for any type to the libretro log.
	// Guarded overloads are dispatched before the prelude's stdout versions.
	chai.eval(R"(
		def print(x) : true { print(to_string(x)); }
		def puts(x) : true { print(to_string(x)); }
	)");

	// ChaiScript Standard Library Additions
	// This adds some basic type definitions to ChaiScript.
	chai.add(bootstrap::standard_library::vector_type<std::vector<int>>("VectorInt"));
	chai.add(bootstrap::standard_library::vector_type<std::vector<float>>("VectorFloat"));
	chai.add(bootstrap::standard_library::vector_type<std::vector<std::string>>("StringVector"));
	chai.add(bootstrap::standard_library::map_type<std::map<std::string, bool>>("StringBoolMap"));
	chai.add(bootstrap::standard_library::map_type<std::map<std::string, int>>("StringIntMap"));
	chai.add(bootstrap::standard_library::map_type<std::map<std::string, float>>("StringFloatMap"));

	// ChaiScript_Extras: String Methods
	auto stringmethods = chaiscript::extras::string_methods::bootstrap();
	chai.add(stringmethods);

	// List
	auto listModule = std::make_shared<chaiscript::Module>();
	chaiscript::bootstrap::standard_library::list_type<std::list<chaiscript::Boxed_Value> >("List", *listModule);
	chai.add(listModule);

	// Add the "love" namespace.
	chai.register_namespace([](chaiscript::Namespace& love) {
		ChaiLove* app = ChaiLove::getInstance();
		love["audio"] = var(std::ref(app->audio));
		love["config"] = var(std::ref(app->config));
		love["data"] = var(std::ref(app->data));
		love["event"] = var(std::ref(app->event));
		love["filesystem"] = var(std::ref(app->filesystem));
		love["font"] = var(std::ref(app->font));
		love["graphics"] = var(std::ref(app->graphics));
		love["image"] = var(std::ref(app->image));
		love["joystick"] = var(std::ref(app->joystick));
		love["keyboard"] = var(std::ref(app->keyboard));
		love["math"] = var(std::ref(app->math));
		love["mouse"] = var(std::ref(app->mouse));
		love["sound"] = var(std::ref(app->sound));
		love["system"] = var(std::ref(app->system));
		love["timer"] = var(std::ref(app->timer));
		love["window"] = var(std::ref(app->window));
	},
	"love");

	// Quad Object.
	chai.add(user_type<Quad>(), "Quad");
	chai.add(constructor<Quad()>(), "Quad");
	chai.add(fun(&Quad::x), "x");
	chai.add(fun(&Quad::y), "y");
	chai.add(fun(&Quad::width), "width");
	chai.add(fun(&Quad::height), "height");
	chai.add(fun(&Quad::sw), "sw");
	chai.add(fun(&Quad::sh), "sh");

	// Point Object.
	chai.add(user_type<Point>(), "Point");
	chai.add(fun(&Point::x), "x");
	chai.add(fun(&Point::y), "y");
	chai.add(constructor<Point()>(), "Point");
	chai.add(constructor<Point(float)>(), "Point");
	chai.add(constructor<Point(float, float)>(), "Point");

	// FileInfo Object.
	chai.add(user_type<FileInfo>(), "FileInfo");
	chai.add(fun(&FileInfo::type), "type");
	chai.add(fun(&FileInfo::size), "size");
	chai.add(fun(&FileInfo::modtime), "modtime");
	chai.add(constructor<FileInfo()>(), "FileInfo");
	chai.add(constructor<FileInfo(const std::string&)>(), "FileInfo");
	chai.add(constructor<FileInfo(const std::string&, int)>(), "FileInfo");
	chai.add(constructor<FileInfo(const std::string&, int, int)>(), "FileInfo");

	// FileData Object.
	chai.add(user_type<FileData>(), "FileData");
	chai.add(fun(&FileData::getSize), "getSize");
	chai.add(fun(&FileData::getFilename), "getFilename");
	chai.add(fun(&FileData::getString), "getString");
	chai.add(fun(&FileData::getExtension), "getExtension");
	chai.add(constructor<FileData(const std::string&)>(), "FileData");

	// Color Object.
	chai.add(user_type<Color>(), "Color");
	chai.add(fun(&Color::r), "r");
	chai.add(fun(&Color::g), "g");
	chai.add(fun(&Color::b), "b");
	chai.add(fun(&Color::a), "a");
	chai.add(constructor<Color()>(), "Color");
	chai.add(constructor<Color(int, int, int)>(), "Color");
	chai.add(constructor<Color(int, int, int, int)>(), "Color");

	// Image Object.
	chai.add(user_type<Image>(), "Image");
	chai.add(fun(&Image::getWidth), "getWidth");
	chai.add(fun(&Image::getHeight), "getHeight");

	// SoundData Object.
	chai.add(user_type<SoundData>(), "SoundData");
	chai.add(fun(&SoundData::isLooping), "isLooping");
	chai.add(fun(&SoundData::isPlaying), "isPlaying");
	chai.add(fun(&SoundData::setLooping), "setLooping");
	chai.add(fun(&SoundData::stop), "stop");
	chai.add(fun(&SoundData::play), "play");
	chai.add(fun(&SoundData::setVolume), "setVolume");
	chai.add(fun(&SoundData::getVolume), "getVolume");

	// Font.
	chai.add(user_type<Font>(), "Font");
	chai.add(fun(&Font::loaded), "loaded");
	chai.add(fun<int, Font>(&Font::getHeight), "getHeight");
	chai.add(fun<int, Font, const std::string&>(&Font::getHeight), "getHeight");
	chai.add(fun<int, Font, const std::string&>(&Font::getWidth), "getWidth");

	// Config
	chai.add(user_type<WindowConfig>(), "WindowConfig");
	chai.add(fun(&WindowConfig::width), "width");
	chai.add(fun(&WindowConfig::height), "height");
	chai.add(fun(&WindowConfig::bbp), "bbp");
	chai.add(fun(&WindowConfig::title), "title");
	chai.add(fun(&WindowConfig::asyncblit), "asyncblit");
	chai.add(fun(&WindowConfig::hwsurface), "hwsurface");
	chai.add(fun(&WindowConfig::doublebuffering), "doublebuffering");
	chai.add(user_type<ModuleConfig>(), "ModuleConfig");
	chai.add(fun(&ModuleConfig::sound), "sound");
	chai.add(user_type<config>(), "Config");
	chai.add(fun(&config::identity), "identity");
	chai.add(fun(&config::version), "version");
	chai.add(fun(&config::window), "window");
	chai.add(fun(&config::modules), "modules");
	chai.add(fun(&config::options), "options");
	chai.add(fun(&config::console), "console");

	// Joystick
	chai.add(user_type<Joystick>(), "Joystick");
	chai.add(fun<bool, Joystick, const std::string&>(&Joystick::isDown), "isDown");
	chai.add(fun<bool, Joystick, int>(&Joystick::isDown), "isDown");
	//chai.add(fun(&Joystick::getName), "getName");
	chai.add(fun(&Joystick::isConnected), "isConnected");
	chai.add(fun(&Joystick::getID), "getID");

	// Graphics
	chai.add(fun(&graphics::rectangle), "rectangle");
	chai.add(fun(&graphics::newImage), "newImage");
	chai.add(fun<love::graphics&, graphics, const std::string&, int, int>(&graphics::print), "print");
	chai.add(fun<love::graphics&, graphics, const std::string&>(&graphics::print), "print");
	chai.add(fun<love::graphics&, graphics, int, int>(&graphics::point), "point");
	chai.add(fun<love::graphics&, graphics, Point*>(&graphics::point), "point");
	chai.add(fun<love::graphics&, graphics, const std::vector<chaiscript::Boxed_Value>&>(&graphics::points), "points");
	chai.add(fun(&graphics::arc), "arc");
	chai.add(fun(&graphics::ellipse), "ellipse");
	chai.add(fun(&graphics::getWidth), "getWidth");
	chai.add(fun(&graphics::getHeight), "getHeight");
	chai.add(fun(&graphics::getDimensions), "getDimensions");
	chai.add(fun(&graphics::circle), "circle");
	chai.add(fun(&graphics::line), "line");
	chai.add(fun(&graphics::newQuad), "newQuad");
	chai.add(fun(&graphics::setDefaultFilter), "setDefaultFilter");
	chai.add(fun(&graphics::getDefaultFilter), "getDefaultFilter");
	chai.add(fun<Font*, graphics, const std::string&, int>(&graphics::newFont), "newFont");
	chai.add(fun<Font*, graphics, const std::string&>(&graphics::newFont), "newFont");
	chai.add(fun<Font*, graphics, const std::string&, int, int, const std::string&>(&graphics::newFont), "newFont");
	chai.add(fun<Font*, graphics, int>(&graphics::newFont), "newFont");
	chai.add(fun<Font*, graphics>(&graphics::newFont), "newFont");
	chai.add(fun<love::graphics&, graphics, Font*>(&graphics::setFont), "setFont");
	chai.add(fun<love::graphics&, graphics>(&graphics::setFont), "setFont");
	chai.add(fun<Font*, graphics>(&graphics::getFont), "getFont");
	chai.add(fun<love::graphics&, graphics, int, int, int, int>(&graphics::setColor), "setColor");
	chai.add(fun<love::graphics&, graphics, int, int, int>(&graphics::setColor), "setColor");
	chai.add(fun<love::graphics&, graphics, int, int, int, int>(&graphics::setBackgroundColor), "setBackgroundColor");
	chai.add(fun<love::graphics&, graphics, int, int, int>(&graphics::setBackgroundColor), "setBackgroundColor");

	chai.add(fun<love::graphics&, graphics, Image*, int, int>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, int, int, float, float, float, float, float>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, int, int, float, float, float, float>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, int, int, float, float, float>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, int, int, float, float>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, int, int, float>(&graphics::draw), "draw");

	chai.add(fun<love::graphics&, graphics, Image*, Quad, int, int>(&graphics::draw), "draw");
	chai.add(fun<love::graphics&, graphics, Image*, Quad>(&graphics::draw), "draw");

	chai.add(fun<love::graphics&, graphics, int, int, int, int>(&graphics::clear), "clear");
	chai.add(fun<love::graphics&, graphics, int, int, int>(&graphics::clear), "clear");
	chai.add(fun<love::graphics&, graphics>(&graphics::clear), "clear");

	// Font
	chai.add(fun(&font::isOpen), "isOpen");

	// Keyboard
	chai.add(fun<bool, keyboard, const std::string&>(&keyboard::isDown), "isDown");
	chai.add(fun<bool, keyboard, int>(&keyboard::isDown), "isDown");
	chai.add(fun(&keyboard::isScancodeDown), "isScancodeDown");
	chai.add(fun(&keyboard::getKeyFromScancode), "getKeyFromScancode");
	chai.add(fun(&keyboard::getScancodeFromKey), "getScancodeFromKey");

	// Event
	chai.add(fun(&event::quit), "quit");

	// Image
	chai.add(fun(&image::newImageData), "newImageData");

	// Filesystem
	chai.add(fun(&filesystem::unmount), "unmount");
	chai.add(fun(&filesystem::read), "read");
	chai.add(fun(&filesystem::isDirectory), "isDirectory");
	chai.add(fun(&filesystem::createDirectory), "createDirectory");
	chai.add(fun(&filesystem::isSymlink), "isSymlink");
	chai.add(fun(&filesystem::isFile), "isFile");
	chai.add(fun(&filesystem::write), "write");
	chai.add(fun(&filesystem::exists), "exists");
	chai.add(fun(&filesystem::getExecutablePath), "getExecutablePath");
	chai.add(fun(&filesystem::getSaveDirectory), "getSaveDirectory");
	chai.add(fun(&filesystem::getInfo), "getInfo");
	chai.add(fun<FileData, filesystem, const std::string&>(&filesystem::newFileData), "newFileData");
	chai.add(fun<FileData, filesystem, const std::string&, const std::string&>(&filesystem::newFileData), "newFileData");
	chai.add(fun(&filesystem::getDirectoryItems), "getDirectoryItems");
	chai.add(fun<bool, filesystem, const std::string&, const std::string&, bool>(&filesystem::mount), "mount");
	chai.add(fun<bool, filesystem, const std::string&, const std::string&>(&filesystem::mount), "mount");
	chai.add(fun<int, filesystem, const std::string&>(&filesystem::getSize), "getSize");
	chai.add(fun<std::vector<std::string>, filesystem, const std::string&>(&filesystem::lines), "lines");
	chai.add(fun<std::vector<std::string>, filesystem, const std::string&, const std::string&>(&filesystem::lines), "lines");
	chai.add(fun(&filesystem::load), "load");
	chai.add(fun(&script::require, this), "require");
	chai.add(fun(&filesystem::getFileExtension), "getFileExtension");
	chai.add(fun(&filesystem::getBasename), "getBasename");
	chai.add(fun(&filesystem::getParentDirectory), "getParentDirectory");

	// System
	chai.add(fun(&system::getOS), "getOS");
	chai.add(fun(&system::getVersion), "getVersion");
	chai.add(fun(&system::getVersionString), "getVersionString");
	chai.add(fun(&system::getUsername), "getUsername");
	chai.add(fun(&system::getClipboardText), "getClipboardText");
	chai.add(fun(&system::setClipboardText), "setClipboardText");
	chai.add(fun<bool, system, const std::string&>(&system::execute), "execute");
	chai.add(fun<bool, system, const std::string&, bool>(&system::execute), "execute");

	// Mouse
	chai.add(fun(&mouse::getX), "getX");
	chai.add(fun(&mouse::getY), "getY");
	chai.add(fun(&mouse::getPosition), "getPosition");
	chai.add(fun<bool, mouse, const std::string&>(&mouse::isDown), "isDown");
	chai.add(fun<bool, mouse, int>(&mouse::isDown), "isDown");

	// Sound
	chai.add(fun<std::shared_ptr<SoundData>, sound, const std::string&>(&sound::newSoundData), "newSoundData");

	// Audio
	chai.add(fun(&audio::play), "play");
	chai.add(fun<std::shared_ptr<SoundData>, audio, const std::string&, const std::string&>(&audio::newSource), "newSource");
	chai.add(fun<std::shared_ptr<SoundData>, audio, const std::string&>(&audio::newSource), "newSource");
	chai.add(fun(&audio::getVolume), "getVolume");
	chai.add(fun(&audio::setVolume), "setVolume");

	// Window
	chai.add(fun(&window::setTitle), "setTitle");
	chai.add(fun(&window::getTitle), "getTitle");
	chai.add(fun<love::window&, window, const std::string&, int>(&window::showMessageBox), "showMessageBox");
	chai.add(fun<love::window&, window, const std::string&>(&window::showMessageBox), "showMessageBox");

	// Timer
	chai.add(fun(&timer::getDelta), "getDelta");
	chai.add(fun(&timer::getFPS), "getFPS");
	chai.add(fun(&timer::step), "step");

	// Joystick
	chai.add(fun(&joystick::getJoysticks), "getJoysticks");
	chai.add(fun(&joystick::getJoystickCount), "getJoystickCount");
	chai.add(fun<bool, joystick, int, const std::string&>(&joystick::isDown), "isDown");
	chai.add(fun<bool, joystick, int, int>(&joystick::isDown), "isDown");
	chai.add(fun(&joystick::operator[]), "[]");

	// Math
	auto mathlib = chaiscript::extras::math::bootstrap();
	chai.add(mathlib);
	chai.add(fun(&math::pi), "pi");
	chai.add(fun(&math::e), "e");
	chai.add(fun(&math::rad), "rad");
	chai.add(fun(&math::degrees), "degrees");
	chai.add(fun<float, math>(&math::random), "random");
	chai.add(fun<float, math, float>(&math::random), "random");
	chai.add(fun<float, math, float, float>(&math::random), "random");
	chai.add(fun<int, math, int>(&math::random), "random");
	chai.add(fun<int, math, int, int>(&math::random), "random");
	chai.add(fun<double, math, double>(&math::random), "random");
	chai.add(fun<double, math, double, double>(&math::random), "random");
	chai.add(fun<love::math&, math, int>(&math::setRandomSeed), "setRandomSeed");
	chai.add(fun<love::math&, math, int, int>(&math::setRandomSeed), "setRandomSeed");
	chai.add(fun(&math::getRandomSeed), "getRandomSeed");

	// Data
	chai.add(fun<std::string, data, const std::string&>(&data::compress), "compress");
	chai.add(fun<std::string, data, const std::string&, int>(&data::compress), "compress");
	chai.add(fun(&data::decompress), "decompress");
	chai.add(fun(&data::hash), "hash");
	chai.add(fun(&data::encode), "encode");
	chai.add(fun(&data::decode), "decode");

	// Ensure the love namespace is imported and ready.
	chai.import("love");

	// Load the conf.chai and main.chai files, where errors would stop the game from loading.
	try {
		require("conf");

		std::string extension(app->filesystem.getFileExtension(file));
		if (extension == "chailove" || extension == "chaigame") {
			mainLoaded = require("main");
		} else {
			// Otherwise, load the actual file.
			std::string filename(app->filesystem.getBasename(file));
			mainLoaded = require(filename);
		}
	}
	catch (const std::exception& e) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] %s", e.what());
		mainLoaded = false;
	}
	catch (const chaiscript::Boxed_Value& value) {
		pntr_app_log_ex(PNTR_APP_LOG_ERROR, "[ChaiLove] [script] %s", describeThrown(value).c_str());
		mainLoaded = false;
	}

	// Find the game functions.
	find(hasload, "load", chaiload);
	find(hasreset, "reset", chaireset);
	find(hasUpdate, "update", chaiupdate);
	find(hasconf, "conf", chaiconf);
	find(hasDraw, "draw", chaidraw);
	find(hasgamepadpressed, "gamepadpressed", chaigamepadpressed);
	find(hasgamepadreleased, "gamepadreleased", chaigamepadreleased);

	find(hasjoystickpressed, "joystickpressed", chaijoystickpressed);

	find(hasjoystickreleased, "joystickreleased", chaijoystickreleased);

	find(hasmousepressed, "mousepressed", chaimousepressed);
	find(hasmousereleased, "mousereleased", chaimousereleased);
	find(hasmousemoved, "mousemoved", chaimousemoved);
	find(haswheelmoved, "wheelmoved", chaiwheelmoved);
	find(haskeypressed, "keypressed", chaikeypressed);
	find(haskeyreleased, "keyreleased", chaikeyreleased);
	find(hasloadstate, "loadstate", chailoadstate);
	find(hassavestate, "savestate", chaisavestate);
	find(hascheatreset, "cheatreset", chaicheatreset);
	find(hascheatset, "cheatset", chaicheatset);
	find(hasexit, "exit", chaiexit);
}

void script::conf(config& t) {
	call(hasconf, "conf(t)", [&] { chaiconf(t); });
}

void script::load() {
	call(hasload, "load()", [&] { chaiload(); });
}

void script::reset() {
	call(hasreset, "reset()", [&] { chaireset(); });
}

void script::update(float delta) {
	call(hasUpdate, "update(delta)", [&] { chaiupdate(delta); });
}

void script::draw() {
	if (hasDraw) {
		call(hasDraw, "draw()", [&] { chaidraw(); });
	} else {
		ChaiLove::getInstance()->graphics.print("ChaiLove: def draw() not found.", 100, 100);
	}
}

void script::gamepadpressed(Joystick* joystick, const std::string& button) {
	call(hasgamepadpressed, "gamepadpressed()", [&] { chaigamepadpressed(joystick, button); });
}

void script::gamepadreleased(Joystick* joystick, const std::string& button) {
	call(hasgamepadreleased, "gamepadreleased()", [&] { chaigamepadreleased(joystick, button); });
}

void script::joystickpressed(Joystick* joystick, int button) {
	call(hasjoystickpressed, "joystickpressed()", [&] { chaijoystickpressed(joystick, button); });
}

void script::joystickreleased(Joystick* joystick, int button) {
	call(hasjoystickreleased, "joystickreleased()", [&] { chaijoystickreleased(joystick, button); });
}

void script::mousepressed(int x, int y, const std::string& button) {
	call(hasmousepressed, "mousepressed()", [&] { chaimousepressed(x, y, button); });
}

void script::mousereleased(int x, int y, const std::string& button) {
	call(hasmousereleased, "mousereleased()", [&] { chaimousereleased(x, y, button); });
}

void script::mousemoved(int x, int y, int dx, int dy) {
	call(hasmousemoved, "mousemoved()", [&] { chaimousemoved(x, y, dx, dy); });
}

void script::wheelmoved(int x, int y) {
	call(haswheelmoved, "wheelmoved()", [&] { chaiwheelmoved(x, y); });
}

void script::keypressed(const std::string& key, int scancode) {
	call(haskeypressed, "keypressed()", [&] { chaikeypressed(key, scancode); });
}

void script::keyreleased(const std::string& key, int scancode) {
	call(haskeyreleased, "keyreleased()", [&] { chaikeyreleased(key, scancode); });
}

/**
 * Call the script's savestate() function and retrieve a string.
 */
std::string script::savestate() {
	// If there is no state data, return an empty string.
	std::string state;
	call(hassavestate, "savestate()", [&] { state = chaisavestate(); });
	return state;
}

/**
 * Pass the state data string over to the script, asking it to load the state.
 */
bool script::loadstate(const std::string& data) {
	// If there is an error in loading the state, return false.
	bool loaded = false;
	call(hasloadstate, "loadstate()", [&] { loaded = chailoadstate(data); });
	return loaded;
}

void script::cheatreset() {
	call(hascheatreset, "cheatreset()", [&] { chaicheatreset(); });
}

void script::cheatset(int index, bool enabled, const std::string& code) {
	call(hascheatset, "cheatset()", [&] { chaicheatset(index, enabled, code); });
}

void script::exit() {
	call(hasexit, "exit()", [&] { chaiexit(); });
}

/**
 * Replaces all instances of a string in a given subject string.
 */
std::string script::replaceString(std::string subject, const std::string& search, const std::string& replace) {
	size_t pos = 0;
	while ((pos = subject.find(search, pos)) != std::string::npos) {
		 subject.replace(pos, search.length(), replace);
		 pos += replace.length();
	}
	return subject;
}

}  // namespace love
