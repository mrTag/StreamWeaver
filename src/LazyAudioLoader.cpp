#include "LazyAudioLoader.h"

#include "godot_cpp/classes/engine.hpp"
#include "godot_cpp/classes/resource_loader.hpp"
#include "godot_cpp/classes/resource_uid.hpp"
#include "godot_cpp/classes/scene_tree.hpp"
#include "godot_cpp/core/class_db.hpp"
#include "godot_cpp/variant/callable.hpp"

using namespace godot;

static String resolve_audio_path(const String& p_path) {
	if (p_path.begins_with("uid://")) {
		ResourceUID* ruid = ResourceUID::get_singleton();
		if (ruid) {
			int64_t id = ruid->text_to_id(p_path);
			if (id != ResourceUID::INVALID_ID && ruid->has_id(id)) {
				return ruid->get_id_path(id);
			}
		}
	}
	return p_path;
}

void StreamWeaverLazyLoaderHelper::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_on_process_frame"), &StreamWeaverLazyLoaderHelper::_on_process_frame);
}

void StreamWeaverLazyLoaderHelper::_on_process_frame() {
	StreamWeaverLazyLoader::get_singleton()->process_on_main_thread();
}

static StreamWeaverLazyLoader* s_loader_singleton = nullptr;

StreamWeaverLazyLoader* StreamWeaverLazyLoader::get_singleton() {
	if (!s_loader_singleton) {
		s_loader_singleton = new StreamWeaverLazyLoader();
	}
	return s_loader_singleton;
}

void StreamWeaverLazyLoader::detach_helper_on_main_thread() {
	if (helper) {
		if (connected_to_tree && Engine::get_singleton()) {
			auto* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop());
			if (tree) {
				Callable cb(helper, "_on_process_frame");
				if (tree->is_connected("process_frame", cb)) {
					tree->disconnect("process_frame", cb);
				}
			}
		}
		memdelete(helper);
		helper = nullptr;
		connected_to_tree = false;
	}
	process_on_main_thread();
	in_flight.clear();
}

void StreamWeaverLazyLoader::shutdown() {
	if (!s_loader_singleton) {
		return;
	}
	s_loader_singleton->detach_helper_on_main_thread();
	{
		s_loader_singleton->queue_lock.lock();
		s_loader_singleton->pending_requests.clear();
		s_loader_singleton->pending_releases.clear();
		s_loader_singleton->queue_lock.unlock();
	}
	delete s_loader_singleton;
	s_loader_singleton = nullptr;
}

void StreamWeaverLazyLoader::register_playback() {
	main_thread_id = std::this_thread::get_id();
	active_playbacks.fetch_add(1, std::memory_order_acq_rel);
	ensure_connected();
}

void StreamWeaverLazyLoader::unregister_playback() {
	int remaining = active_playbacks.fetch_sub(1, std::memory_order_acq_rel) - 1;
	if (remaining <= 0 && std::this_thread::get_id() == main_thread_id) {
		active_playbacks.store(0, std::memory_order_release);
		detach_helper_on_main_thread();
	}
}

void StreamWeaverLazyLoader::ensure_connected() {
	main_thread_id = std::this_thread::get_id();
	if (connected_to_tree && helper) {
		return;
	}
	if (!Engine::get_singleton()) {
		return;
	}
	auto* tree = Object::cast_to<SceneTree>(Engine::get_singleton()->get_main_loop());
	if (!tree) {
		return;
	}
	if (!helper) {
		helper = memnew(StreamWeaverLazyLoaderHelper);
	}
	Callable cb(helper, "_on_process_frame");
	if (!tree->is_connected("process_frame", cb)) {
		tree->connect("process_frame", cb);
	}
	connected_to_tree = true;
}

std::shared_ptr<StreamWeaverLazyAudioHandle> StreamWeaverLazyLoader::request_load(const String& p_path, float p_normalized_start_offset) {
	auto handle = std::make_shared<StreamWeaverLazyAudioHandle>();
	handle->path = p_path;
	handle->normalized_start_offset = p_normalized_start_offset;

	if (p_path.is_empty()) {
		handle->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
		return handle;
	}

	queue_lock.lock();
	pending_requests.push_back(handle);
	queue_lock.unlock();
	return handle;
}

void StreamWeaverLazyLoader::release(std::shared_ptr<StreamWeaverLazyAudioHandle>&& p_handle) {
	if (!p_handle) {
		return;
	}
	p_handle->state.store(StreamWeaverLazyAudioHandle::STATE_CANCELLED, std::memory_order_release);
	if (std::this_thread::get_id() == main_thread_id) {
		if (p_handle->playback.is_valid()) {
			p_handle->playback->stop();
			p_handle->playback.unref();
		}
		p_handle->stream.unref();
		p_handle.reset();
		return;
	}
	queue_lock.lock();
	pending_releases.push_back(std::move(p_handle));
	queue_lock.unlock();
}

void StreamWeaverLazyLoader::pump() {
	process_on_main_thread();
}

void StreamWeaverLazyLoader::process_on_main_thread() {
	std::vector<std::shared_ptr<StreamWeaverLazyAudioHandle>> new_requests;
	std::vector<std::shared_ptr<StreamWeaverLazyAudioHandle>> releases;

	queue_lock.lock();
	new_requests.swap(pending_requests);
	releases.swap(pending_releases);
	queue_lock.unlock();

	for (auto& h : releases) {
		if (h) {
			if (h->playback.is_valid()) {
				h->playback->stop();
				h->playback.unref();
			}
			h->stream.unref();
		}
	}
	releases.clear();

	ResourceLoader* rl = ResourceLoader::get_singleton();
	if (!rl) {
		for (auto& h : new_requests) {
			if (h && h->state.load(std::memory_order_acquire) == StreamWeaverLazyAudioHandle::STATE_LOADING) {
				h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
			}
		}
		return;
	}

	for (auto& h : new_requests) {
		if (!h || h->state.load(std::memory_order_acquire) != StreamWeaverLazyAudioHandle::STATE_LOADING) {
			continue;
		}
		h->path = resolve_audio_path(h->path);
		if (h->path.is_empty()) {
			h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
			continue;
		}
		if (rl->has_cached(h->path)) {
			Ref<Resource> res = rl->get_cached_ref(h->path);
			Ref<AudioStream> as = res;
			if (as.is_valid()) {
				Ref<AudioStreamPlayback> pb = as->instantiate_playback();
				if (pb.is_valid()) {
					double len = as->get_length();
					double start_pos = (h->normalized_start_offset >= 0.0f && len > 0.0)
						? static_cast<double>(Math::clamp(h->normalized_start_offset, 0.0f, 0.99f)) * len
						: 0.0;
					pb->start(start_pos);
					h->stream = as;
					h->playback = pb;
					h->stream_length = len;
					if (h->state.load(std::memory_order_acquire) == StreamWeaverLazyAudioHandle::STATE_LOADING) {
						h->state.store(StreamWeaverLazyAudioHandle::STATE_READY, std::memory_order_release);
					} else {
						pb->stop();
						h->playback.unref();
						h->stream.unref();
					}
					continue;
				}
			}
		}

		Error err = rl->load_threaded_request(h->path, "AudioStream", false, ResourceLoader::CACHE_MODE_REUSE);
		if (err != OK) {
			h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
			continue;
		}
		in_flight.push_back(std::move(h));
	}

	for (int i = static_cast<int>(in_flight.size()) - 1; i >= 0; --i) {
		auto& h = in_flight[i];
		if (!h) {
			in_flight.erase(in_flight.begin() + i);
			continue;
		}
		int cur_state = h->state.load(std::memory_order_acquire);
		ResourceLoader::ThreadLoadStatus status = rl->load_threaded_get_status(h->path);

		if (cur_state == StreamWeaverLazyAudioHandle::STATE_CANCELLED) {
			if (status == ResourceLoader::THREAD_LOAD_LOADED) {
				// Drain the threaded load entry so Godot doesn't keep it pinned in its internal table.
				Ref<Resource> discarded = rl->load_threaded_get(h->path);
				discarded.unref();
				in_flight.erase(in_flight.begin() + i);
			} else if (status != ResourceLoader::THREAD_LOAD_IN_PROGRESS) {
				in_flight.erase(in_flight.begin() + i);
			}
			continue;
		}

		if (status == ResourceLoader::THREAD_LOAD_IN_PROGRESS) {
			continue;
		}

		if (status == ResourceLoader::THREAD_LOAD_LOADED) {
			Ref<Resource> res = rl->load_threaded_get(h->path);
			Ref<AudioStream> as = res;
			if (as.is_valid()) {
				Ref<AudioStreamPlayback> pb = as->instantiate_playback();
				if (pb.is_valid()) {
					double len = as->get_length();
					double start_pos = (h->normalized_start_offset >= 0.0f && len > 0.0)
						? static_cast<double>(Math::clamp(h->normalized_start_offset, 0.0f, 0.99f)) * len
						: 0.0;
					pb->start(start_pos);
					h->stream = as;
					h->playback = pb;
					h->stream_length = len;
					if (h->state.load(std::memory_order_acquire) == StreamWeaverLazyAudioHandle::STATE_LOADING) {
						h->state.store(StreamWeaverLazyAudioHandle::STATE_READY, std::memory_order_release);
					} else {
						pb->stop();
						h->playback.unref();
						h->stream.unref();
					}
				} else {
					h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
				}
			} else {
				h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
			}
			in_flight.erase(in_flight.begin() + i);
		} else {
			h->state.store(StreamWeaverLazyAudioHandle::STATE_FAILED, std::memory_order_release);
			in_flight.erase(in_flight.begin() + i);
		}
	}
}
