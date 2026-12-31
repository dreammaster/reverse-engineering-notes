# Audio busses

The audio busses of engine 5.0.3 and later: `audioBus.{h,cpp}` (the bus classes) and `audioBusManager.{h,cpp}` (which
busses play, their fades, and the mixer busses). Reconstructed from the player of Nine Noir Lives (5.3, with symbols).

## What the games use

| Game | busses in the data | scenes with busses | "fade bus" parts (command 169) |
|---|---|---|---|
| Nine Noir Lives | 153 | 95 | 1 |
| Dude, Where Is My Beer? | 49 | 18 | 29 |
| Not Another Weekend | 15 | 75 | 49 |
| Night of the Rabbit, Chains of Satinav, Anna's Quest | 3 mixer busses | 0 | 0 |
| Deponia 1 to 4, Pillars, The Whispered World Special Edition | 0 | 0 | 0 |

In the three 5.3 games the music and the background effects of a scene are busses (the scene has no background music).

## How it works

- A bus is an object of table 37. `AudioBusType`: 0 mix, 1 mixer, 2 random, 3 sound, 4 sync, 5 switch, 6 effect,
  7 generator. `AudioBusSettings` is JSON with `'` for `"` (and a backtick for `'`); `AudioBusLinks` are the busses in it,
  `AudioBusLinkedObjects` the values that `sx` (an index) names, `AudioBusOutputBus` the mixer it goes through.
- A scene (`SceneAudioBusses`): the busses that play already go on, those of the scene before fade out over 400 ms, new
  ones fade in over 400 ms.
- Command 169: the link is the bus, `ActionPartInt` 0 in / 1 out, `ActionPartAltInt` the milliseconds and
  `ActionPartAltInt2` the curve (1 square root, 2 square, 3 sixth power, else linear).
- The mixer busses are those in `GameAudioMixLinks`. `eMusicVolume`, `eSoundVolume`, `eSpeechVolume` and `eMovieVolume`
  take the general volumes as `ln(percent / 100) * 10` dB. An ordinary sound has its general volume already, so it gets
  only what the settings of its mixer busses add (Dude: speech -6 dB, walking -11 dB).
- `TSoundBase::CleanUp()` leaves the busses alone, as the original does: only reading the mixers drops them.

## Differences from the original

- The busses render at the output rate (48000 Hz), not at 44100 with OpenAL resampling.
- The sound files are read when a bus is made, on the engine's thread; the original reads them as they are needed.
- Followed values are copied once a frame (`Update()`); the rendering thread reads no game data.
- A crossfade and a jump of a sync bus are computed per block (1024 frames); the original also ramps the last samples
  before a jump down.
- A switch that waits for a value that selects nothing is silent instead of over, if it is continuous or crossfades.

## Not reconstructed (no game of the list uses them)

The generator bus (type 7, a script), effects (type 6, the mixers' `send`), bus events (`EventStartBus`,
`EventStopBus`, `AudioBusEvents`), sync markers of types 3 (beats) and 4 (transition region).

## Porting to ScummVM

Sources to bring over: `soundengine/audioBus.{h,cpp}`, `soundengine/audioBusManager.{h,cpp}`, and the changes in
`soundengine/TSoundManager.h` (`LoadMixers`, `FadeInBus`, `FadeOutBus`), `v503/TSoundBase.{h,cpp}`,
`v503/TSoundFFMPEG.{h,cpp}` (`_mixerGain`), `vsplayer/actions/TGActionCommands2.cpp` (`cmdFadeBus`) and
`vsplayer/control/gameControl.cpp` (`LoadMixers` after the data are read). `utils/Json.{h,cpp}` is not needed: use
`Common::JSON` (note that it tells integers from other numbers, and the settings hold both for the same member).

### The mixer

- **One channel per active bus.** `AudioBusBridge` becomes an `Audio::AudioStream` (stereo) played with
  `Mixer::playStream(..., DisposeAfterUse::NO)` at volume 255. It renders in float; clamp to `int16` at the end (an
  automation may take a gain to 2). `endOfData()` is true once the bus is over or has faded out.
- **Rate.** `kBusSampleRate` is a constant here. Make it `g_system->getMixer()->getOutputRate()` (it is used for the
  time of the busses, resampling, fades and the filters) and report it from `getRate()`.
- **Lock order.** Here `AudioMixer::Lock()` is held while adding and removing sources. In ScummVM the mixer holds its
  own mutex while it calls `readBuffer()`, so use a `Common::Mutex` of the manager in `readBuffer()` and `update()`,
  and call `playStream()` / `stopHandle()` **without** holding it (collect the finished bridges under the mutex, stop
  them after). Otherwise the two threads can deadlock.
- **Pausing.** `pauseAll` / `continueAll` can stay as flags or use `pauseHandle()`.
- **General volumes, once.** The port gives its channels a `SoundType`, and ScummVM applies the music, SFX and speech
  volumes to it. Play a bus with the type of the master above its mixer (`eMusicVolume`: music, `eSoundVolume`: SFX,
  `eSpeechVolume`: speech) and then leave the master gain out of `BusMixer::values`, or play it as
  `kPlainSoundType` and keep it. Not both. The original's curve is `(percent / 100) ^ 1.15`.
- **Nothing else** is needed from `Audio::Mixer`: balance, fades, pitch, filters and crossfades are done inside the
  stream.

### Decoding

- `AudioSourceBus` decodes through `soundengine::AudioDataSource`. Use `Audio::SeekableAudioStream` from a memory
  stream instead (`makeVorbisStream`, `makeOpusStream`, `makeWAVStream`; `rewind()` for a loop, `seek()`,
  `getRate()`, `isStereo()`). A clone of a bus needs its own stream over the same bytes, and streams are made on the
  mixer's thread.
- **Waves are needed.** Dude has bus sounds that are `.wav`, and the port's `createFileSoundStream()` returns nothing
  for anything but Ogg. Add `makeWAVStream` there too.

### Other

- `RandomBus` uses `RandF()`: give the busses a `Common::RandomSource` of their own, used under the manager's mutex.
- `historyOf()` has a function-local `static std::map` (the sounds a random bus played lately); move it into the
  manager, following the port's rule about statics.
- The names of the mixer buses' class differ from the original only here (`BusMixer`, because `soundengine::AudioMixer`
  is the output mixer of the standalone player); the port may give it its original name.
