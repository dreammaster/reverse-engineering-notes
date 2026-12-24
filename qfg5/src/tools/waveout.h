/* Plays what a Mixer renders on the default wave output (Windows). The buffers are refilled by pump(), which the program's loop calls often:
   nothing runs behind its back, so the mixer needs no locking. */
#ifndef QFG5_TOOLS_WAVEOUT_H
#define QFG5_TOOLS_WAVEOUT_H

#ifdef _WIN32

#include "../mixer.h"
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

class WaveOut {
public:
	WaveOut() : muted(false), _device(NULL) {
	}
	~WaveOut() {
		close();
	}
	bool open() {
		WAVEFORMATEX format = {};
		format.wFormatTag = WAVE_FORMAT_PCM;
		format.nChannels = 2;
		format.nSamplesPerSec = Mixer::kRate;
		format.wBitsPerSample = 16;
		format.nBlockAlign = 4;
		format.nAvgBytesPerSec = Mixer::kRate * 4;
		if (waveOutOpen(&_device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
			_device = NULL;
			return false;
		}
		for (int i = 0; i < kBuffers; i++) {
			memset(&_headers[i], 0, sizeof(WAVEHDR));
			_headers[i].lpData = (LPSTR)_samples[i];
			_headers[i].dwBufferLength = sizeof(_samples[i]);
			waveOutPrepareHeader(_device, &_headers[i], sizeof(WAVEHDR));
			_headers[i].dwFlags |= WHDR_DONE;
		}
		return true;
	}
	void pump(Mixer &mixer) {
		if (!_device)
			return;
		for (int i = 0; i < kBuffers; i++) {
			if (!(_headers[i].dwFlags & WHDR_DONE))
				continue;
			mixer.render(_samples[i], kFrames);
			if (muted)
				memset(_samples[i], 0, sizeof(_samples[i]));
			_headers[i].dwFlags &= ~WHDR_DONE;
			waveOutWrite(_device, &_headers[i], sizeof(WAVEHDR));
		}
	}
	void close() {
		if (!_device)
			return;
		waveOutReset(_device);
		for (int i = 0; i < kBuffers; i++)
			waveOutUnprepareHeader(_device, &_headers[i], sizeof(WAVEHDR));
		waveOutClose(_device);
		_device = NULL;
	}

	bool muted;

private:
	enum { kBuffers = 6, kFrames = 1024 };
	HWAVEOUT _device;
	WAVEHDR _headers[kBuffers];
	int16_t _samples[kBuffers][kFrames * 2];
};

#endif
#endif
