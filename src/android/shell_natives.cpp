// The native methods of ShellActivity, found by name in libmain.so.
#include <SDL3/SDL_events.h>
#include <jni.h>

#include "vulkan_probe.hpp"

extern "C" JNIEXPORT jboolean JNICALL
Java_io_github_someoneisworking_opensu_ShellActivity_findsVulkanDevice(JNIEnv* /*env*/,
                                                                       jclass /*type*/) {
    return opensu::android::findsVulkanDevice() ? JNI_TRUE : JNI_FALSE;
}

/// The Activity has something for the shell's loop to ask it for.
extern "C" JNIEXPORT void JNICALL
Java_io_github_someoneisworking_opensu_ShellActivity_askShell(JNIEnv* /*env*/, jclass /*type*/) {
    SDL_Event event{};
    event.type = SDL_EVENT_USER;
    SDL_PushEvent(&event);
}
