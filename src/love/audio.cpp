#include "audio.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "Types/Audio/SoundData.h"
#include "../ChaiLove.h"
#include "sound.h"
#include "audio/conversion/float_to_s16.h"

using love::Types::Audio::SoundData;

namespace love {

bool audio::play(SoundData* soundData) {
    if (soundData == NULL) {
        return false;
    }
    return soundData->play();
}

std::shared_ptr<SoundData> audio::newSource(const std::string& filename) {
	std::vector<std::shared_ptr<SoundData>>& sounds = ChaiLove::getInstance()->sound.sounds;

	// Release sources the script no longer references that have finished playing.
	sounds.erase(std::remove_if(sounds.begin(), sounds.end(),
		[](const std::shared_ptr<SoundData>& s) {
			return s.use_count() == 1 && !s->isPlaying();
		}), sounds.end());

	std::shared_ptr<SoundData> newSound = std::make_shared<SoundData>(filename);
	if (newSound->isLoaded()) {
		sounds.push_back(newSound);
		return newSound;
	}
	return nullptr;
}

std::shared_ptr<SoundData> audio::newSource(const std::string& filename, const std::string& type) {
	return newSource(filename);
}

float audio::getVolume() {
	return m_volume;
}

audio& audio::setVolume(float volume) {
	if (volume < 0.0f) {
		volume = 0.0f;
	} else if (volume > 1.0f) {
		volume = 1.0f;
	}
	m_volume = volume;

	// Re-apply each source's volume, scaled by the new master volume.
	for (const std::shared_ptr<SoundData>& sound : ChaiLove::getInstance()->sound.sounds) {
		sound->setVolume(sound->getVolume());
	}
	return *this;
}
}  // namespace love
