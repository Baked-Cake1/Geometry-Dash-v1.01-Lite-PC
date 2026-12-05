// Project-authored threading adapter for the pinned Cocos2d-x 2.2.6 Win32
// CCTextureCache overlay. It intentionally exposes only the operations needed
// there and does not implement or impersonate the POSIX pthread API.
#pragma once

#include <condition_variable>
#include <mutex>
#include <thread>

namespace gd101::cocos_threading {

using thread_handle = int;
using mutex = std::mutex;
using condition = std::condition_variable;

inline int mutex_init(mutex*, const void*) noexcept { return 0; }
inline int mutex_destroy(mutex*) noexcept { return 0; }
inline int mutex_lock(mutex* value) {
    value->lock();
    return 0;
}
inline int mutex_unlock(mutex* value) {
    value->unlock();
    return 0;
}
inline int condition_init(condition*, const void*) noexcept { return 0; }
inline int condition_destroy(condition*) noexcept { return 0; }
inline int condition_signal(condition* value) noexcept {
    value->notify_one();
    return 0;
}
inline int condition_wait(condition* value, mutex* lockable) {
    std::unique_lock<mutex> lock(*lockable, std::adopt_lock);
    value->wait(lock);
    lock.release();  // Return with the caller's mutex held, like pthread_cond_wait.
    return 0;
}
inline int thread_create(thread_handle* handle, const void*, void* (*start)(void*), void* argument) noexcept {
    try {
        std::thread worker([start, argument] { (void)start(argument); });
        worker.detach();  // Upstream code never joins or otherwise reads the handle.
        *handle = 1;
        return 0;
    } catch (...) {
        *handle = 0;
        return -1;
    }
}

}  // namespace gd101::cocos_threading
