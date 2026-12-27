// What the sound engines of both versions (v501/, v503/) need of the stream of a sound.
#pragma once

#include "stubs/WxStub.h"

namespace Visionnaire {
namespace Shared {

/** What the engine needs of the stream of a sound (the OpenAL source and its buffers in the original). */
class TSoundStream {
public:
	virtual ~TSoundStream() {}

	/** The stream plays (from the place it is at). */
	virtual void Play() = 0;
	virtual void Pause() = 0;
	virtual void Stop() = 0;
	/** Whether it plays now (not paused or stopped). */
	virtual bool IsPlaying() const = 0;
	/** Whether the sound is over: it has been played to its end (and does not loop). */
	virtual bool HasEnded() const = 0;
	/** The volume (0 to 1) and the place of the sound between the speakers (-1 to 1). */
	virtual void SetGain(float gain) = 0;
	virtual void SetPan(float pan) = 0;
	virtual bool IsLoop() const = 0;
	virtual void SetLoop(bool loop) = 0;
	/** Milliseconds. */
	virtual int GetOffset() const = 0;
	virtual void SetOffset(int milliseconds) = 0;
	virtual int GetDuration() const = 0;
	/** The average volume of the samples that play now. */
	virtual float GetSampleAverage() const = 0;
};

/** The stream that decodes a file of the game's data and mixes it (TSoundStreams.cpp); null: the file cannot be played. */
TSoundStream *createFileSoundStream(const wxFileName &file, bool loop);

} // End of namespace Shared
} // End of namespace Visionnaire
