// The native methods of ShellActivity, found by name in libmain.so.
#include <jni.h>

#include "vulkan_probe.hpp"

extern "C" JNIEXPORT jboolean JNICALL
Java_io_github_someoneisworking_opensu_ShellActivity_findsVulkanDevice(JNIEnv* /*env*/,
                                                                       jclass /*type*/) {
    return opensu::android::findsVulkanDevice() ? JNI_TRUE : JNI_FALSE;
}
