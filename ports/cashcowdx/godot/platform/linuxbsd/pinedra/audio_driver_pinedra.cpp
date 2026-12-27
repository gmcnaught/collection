// See audio_driver_pinedra.h.

#include "audio_driver_pinedra.h"

#include <SDL2/SDL.h>

void AudioDriverPinedra::_callback(void *p_self, uint8_t *r_stream, int p_bytes) {
	AudioDriverPinedra *self = static_cast<AudioDriverPinedra *>(p_self);
	int16_t *out = reinterpret_cast<int16_t *>(r_stream);
	const int count = p_bytes / 2;
	if (uint32_t(count) > self->samples.size()) {
		memset(r_stream, 0, p_bytes);
		return;
	}
	self->lock();
	self->start_counting_ticks();
	self->audio_server_process(count / 2, self->samples.ptr());
	self->stop_counting_ticks();
	self->unlock();
	for (int i = 0; i < count; i++) {
		out[i] = int16_t(self->samples[i] >> 16);
	}
}

Error AudioDriverPinedra::init() {
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
		ERR_PRINT(vformat("SDL has no sound: %s.", SDL_GetError()));
		return ERR_CANT_OPEN;
	}
	audio = true;
	SDL_AudioSpec want = {}, have = {};
	want.freq = mix_rate;
	want.format = AUDIO_S16SYS;
	want.channels = 2;
	want.samples = frames;
	want.callback = _callback;
	want.userdata = this;
	device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
	if (device == 0) {
		ERR_PRINT(vformat("SDL can't open the sound device: %s.", SDL_GetError()));
		finish();
		return ERR_CANT_OPEN;
	}
	frames = have.samples;
	samples.resize(frames * 2);
	return OK;
}

void AudioDriverPinedra::start() {
	SDL_PauseAudioDevice(device, 0);
}

void AudioDriverPinedra::finish() {
	if (device != 0) {
		SDL_CloseAudioDevice(device);
		device = 0;
	}
	if (audio) {
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		audio = false;
	}
}
