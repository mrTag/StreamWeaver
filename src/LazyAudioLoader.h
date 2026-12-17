#ifndef STREAMWEAVER_LAZY_AUDIO_LOADER_H
#define STREAMWEAVER_LAZY_AUDIO_LOADER_H

#include "godot_cpp/classes/audio_stream.hpp"
#include "godot_cpp/classes/audio_stream_playback.hpp"
#include "godot_cpp/classes/object.hpp"
#include "godot_cpp/templates/spin_lock.hpp"
#include "godot_cpp/variant/string.hpp"

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

struct StreamWeaverLazyAudioHandle {
	enum State : int {
		STATE_LOADING = 0,
		STATE_READY = 1,
		STATE_FAILED = 2,
		STATE_CANCELLED = 3,
	};

	std::atomic<int> state{ STATE_LOADING };
	godot::String path;
	float normalized_start_offset = -1.0f;

	// Written on main thread before STATE_READY release; freed on main thread via release().
	godot::Ref<godot::AudioStream> stream;
	godot::Ref<godot::AudioStreamPlayback> playback;
	double stream_length = 0.0;

	bool is_ready() const {
		int s = state.load(std::memory_order_acquire);
		return s == STATE_READY || s == STATE_FAILED;
	}
	bool has_playback() const {
		return state.load(std::memory_order_acquire) == STATE_READY && playback.is_valid();
	}
};

class StreamWeaverLazyLoaderHelper : public godot::Object {
	GDCLASS(StreamWeaverLazyLoaderHelper, godot::Object)

protected:
	static void _bind_methods();

public:
	void _on_process_frame();
};

class StreamWeaverLazyLoader {
	godot::SpinLock queue_lock;
	std::vector<std::shared_ptr<StreamWeaverLazyAudioHandle>> pending_requests;
	std::vector<std::shared_ptr<StreamWeaverLazyAudioHandle>> pending_releases;
	std::vector<std::shared_ptr<StreamWeaverLazyAudioHandle>> in_flight;

	StreamWeaverLazyLoaderHelper* helper = nullptr;
	bool connected_to_tree = false;
	std::thread::id main_thread_id;
	std::atomic<int> active_playbacks{ 0 };

	void process_on_main_thread();
	void detach_helper_on_main_thread();
	friend class StreamWeaverLazyLoaderHelper;

public:
	static StreamWeaverLazyLoader* get_singleton();
	static void shutdown();

	// Must be called from the main thread (e.g. during playback initialize / destroy).
	void register_playback();
	void unregister_playback();
	void ensure_connected();

	// Safe to call from audio or main thread.
	std::shared_ptr<StreamWeaverLazyAudioHandle> request_load(const godot::String& p_path, float p_normalized_start_offset = -1.0f);
	void release(std::shared_ptr<StreamWeaverLazyAudioHandle>&& p_handle);

	// Main-thread manual pump (also invoked automatically each process_frame).
	void pump();
};

#endif // STREAMWEAVER_LAZY_AUDIO_LOADER_H
