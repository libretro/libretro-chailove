#ifndef SRC_LOVE_SOUND_H_
#define SRC_LOVE_SOUND_H_

#include "Types/Audio/SoundData.h"
#include <memory>
#include <string>
#include <vector>
#include "libretro.h"

namespace love {

/**
 * This module is responsible for decoding sound files. It can't play the sounds, see love.audio for that.
 */
class sound {
	public:
	bool load(pntr_app* application);
	bool isLoaded();
	bool hasAudio();
	void unload();

	~sound();

	/**
	 * Creates a new SoundData.
	 *
	 * Supported file types include:
	 * - WAV
	 * - OGG
	 *
	 * @param filename The file name of the file to load.
	 *
	 * @return A new SoundData object, NULL if loading failed. It is released
	 *   once the script no longer references it and it has finished playing.
	 *
	 * @code
	 * global boom
	 * def load() {
	 *   boom = love.sound.newSoundData("boom.wav")
	 * }
	 *
	 * def joystickpressed(joystick, button) {
	 *   love.audio.play(boom)
	 * }
	 * @endcode
	 */
	std::shared_ptr<Types::Audio::SoundData> newSoundData(const std::string& filename);

	/**
	 * The loaded sources. Keeps sources alive while they play, even when the
	 * script has dropped them.
	 */
	std::vector<std::shared_ptr<Types::Audio::SoundData>> sounds;

	bool m_loaded = false;
	retro_audio_sample_t audio_cb = NULL;
	retro_audio_sample_batch_t audio_batch_cb = NULL;

	pntr_app* app = NULL;
};

}  // namespace love

#endif  // SRC_LOVE_SOUND_H_
