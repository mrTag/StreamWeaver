#ifndef STREAMWEAVER_DRONE_SYNTH_MUTABLE_H
#define STREAMWEAVER_DRONE_SYNTH_MUTABLE_H

#include <memory>

namespace drone_synth {

// Per-instance wrapper around upstream MIT Mutable Instruments Plaits engines
// (6 tonal + 2 noise) for one drone voice. Uses PIMPL to keep third-party
// headers isolated from StreamWeaver's warning profile.
class MutableVoiceBank {
public:
	MutableVoiceBank();
	~MutableVoiceBank();

	MutableVoiceBank(const MutableVoiceBank&) = delete;
	MutableVoiceBank& operator=(const MutableVoiceBank&) = delete;

	void init(float sample_rate);
	void reset();

	// engine_id: 1..6 matching EngineType (PlaitsVA..Swarm).
	void render_osc(
			int engine_id,
			float midi_note,
			float timbre,
			float morph,
			float harmonics,
			float* out,
			int frames);

	// noise_id: 1 = Filtered (NoiseEngine), 2 = Particle (ParticleEngine).
	void render_noise(
			int noise_id,
			float midi_note,
			float color,
			float morph,
			float* out,
			int frames);

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};

// Per-instance wrapper around upstream MIT Mutable Instruments Rings
// sympathetic strings (8 strings, stereo output).
class MutableSympatheticStrings {
public:
	MutableSympatheticStrings();
	~MutableSympatheticStrings();

	MutableSympatheticStrings(const MutableSympatheticStrings&) = delete;
	MutableSympatheticStrings& operator=(const MutableSympatheticStrings&) = delete;

	void init(float sample_rate);
	void reset();

	void process(
			float tonic_midi,
			float structure,
			float brightness,
			float damping,
			float position,
			const float* mono_in,
			float* out_l,
			float* out_r,
			int frames);

private:
	struct Impl;
	std::unique_ptr<Impl> impl;
};

} // namespace drone_synth

#endif // STREAMWEAVER_DRONE_SYNTH_MUTABLE_H
