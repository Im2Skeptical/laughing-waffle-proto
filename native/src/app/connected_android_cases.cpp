#include "connected_android_cases.hpp"
#include "connected_cases.hpp"
#include "connected_shell.hpp"

#include <SDL3/SDL.h>
#include <jni.h>

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace {

struct Request {
    std::string bytes, error;
    bool fromLink{};
};

std::mutex requestMutex;
std::optional<Request> request;
std::atomic<bool> pending{};

}

extern "C" JNIEXPORT void JNICALL Java_org_waffle_nativedemo_DevWaffleActivity_caseReady(
    JNIEnv* env, jclass, jbyteArray bytes, jstring error, jboolean fromLink)
{
    Request incoming;
    incoming.fromLink = fromLink;
    if (error) {
        const auto* message = env->GetStringUTFChars(error, nullptr);
        if (!message) return;
        incoming.error = message;
        env->ReleaseStringUTFChars(error, message);
    } else if (bytes) {
        const auto size = env->GetArrayLength(bytes);
        if (static_cast<std::size_t>(size) > waffle::connected::maxCaseBytes)
            incoming.error = "Case exceeds the 8 MiB size limit.";
        else {
            incoming.bytes.resize(size);
            env->GetByteArrayRegion(bytes, 0, size, reinterpret_cast<jbyte*>(incoming.bytes.data()));
            if (env->ExceptionCheck()) return;
        }
    } else return;
    const std::lock_guard lock(requestMutex);
    request = std::move(incoming);
    pending.store(true, std::memory_order_release);
}

namespace waffle::connected {

bool openAndroidBuilds()
{
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return false;
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!activity) return false;
    auto type = env->GetObjectClass(activity);
    const auto open = type ? env->GetMethodID(type, "openBuilds", "()V") : nullptr;
    if (open) env->CallVoidMethod(activity, open);
    const bool failed = env->ExceptionCheck();
    if (failed) env->ExceptionClear();
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    return open && !failed;
}

void pollAndroidCase(Session& session, Shell& shell)
{
    if (!pending.load(std::memory_order_acquire) || session.busy() || session.suspended() ||
        shell.choosingFile() || shell.caseOperationPending()) return;
    auto incoming = [] {
        const std::lock_guard lock(requestMutex);
        pending.store(false, std::memory_order_release);
        return std::exchange(request, std::nullopt);
    }();
    if (!incoming) return;
    try {
        if (!incoming->error.empty()) throw std::invalid_argument(incoming->error);
        auto file = std::make_shared<CaseFile>(parseCase(incoming->bytes));
        if (!shell.openCase(std::move(file), incoming->fromLink))
            throw std::runtime_error("Recover the current save before opening a case.");
    } catch (const std::exception& error) {
        SDL_Log("WaffleCase rejected: %s", error.what());
        if (shell.screen() == Screen::game) shell.pause(error.what());
        else shell.caseError(error.what());
    }
}

}
