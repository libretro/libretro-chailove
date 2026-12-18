#include <memory>
#include <vector>
#include <string>
#include "sound.h"
#include "pntr_app.h"
#include "../ChaiLove.h"
#include "Types/Audio/SoundData.h"
//#include "audio/audio_mixer.h"
//#include "audio/conversion/float_to_s16.h"
#include "libretro.h"

using ::ChaiLove;
using love::Types::Audio::SoundData;

namespace love {

bool sound::load(pntr_app* application) {
	app = application;
	m_loaded = true;
	return true;
}

sound::~sound() {
	unload();
}

bool sound::isLoaded() {
	return m_loaded;
}

void sound::unload() {
	// Unload explicitly, in case anything still holds a reference to a source.
	for (const std::shared_ptr<SoundData>& sound : sounds) {
		sound->unload();
	}
	sounds.clear();

	m_loaded = false;
	app = NULL;
}

std::shared_ptr<SoundData> sound::newSoundData(const std::string& filename) {
	return ChaiLove::getInstance()->audio.newSource(filename);
}

}  // namespace love
