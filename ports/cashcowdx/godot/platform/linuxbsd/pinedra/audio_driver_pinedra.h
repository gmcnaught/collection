// The game's sound through SDL2, whose own thread asks for it.

#ifndef AUDIO_DRIVER_PINEDRA_H
#define AUDIO_DRIVER_PINEDRA_H

#include "core/os/mutex.h"
#include "core/templates/local_vector.h"
#include "servers/audio_server.h"

class AudioDriverPinedra : public AudioDriver {
	Mutex mutex;
	uint32_t device = 0;
	bool audio = false;
	int mix_rate = 48000; // the MiSTer's own, so that nothing resamples after Godot's mixer
	int frames = 512;
	LocalVector<int32_t> samples;

	static void _callback(void *p_self, uint8_t *r_stream, int p_bytes);

public:
	virtual const char *get_name() const override { return "Pinedra"; }

	virtual Error init() override;
	virtual void start() override;
	virtual int get_mix_rate() const override { return mix_rate; }
	virtual SpeakerMode get_speaker_mode() const override { return SPEAKER_MODE_STEREO; }
	virtual float get_latency() override { return float(frames) / mix_rate; }

	virtual void lock() override { mutex.lock(); }
	virtual void unlock() override { mutex.unlock(); }
	virtual void finish() override;
};

#endif // AUDIO_DRIVER_PINEDRA_H
