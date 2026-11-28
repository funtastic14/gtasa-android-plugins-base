LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_CPP_EXTENSION := .cpp .cc

LOCAL_MODULE := VehicleLEDSystem

LOCAL_SRC_FILES := main.cpp \
    src/logic.cpp \
    src/vehicle_manager.cpp \
    src/vehicle_geometry_reader.cpp \
    src/vehicle_light_engine.cpp \
    src/native_rgb_texture_manager.cpp \
    src/vehicle_profile_manager.cpp \
    src/profile_placement_manager.cpp \
    src/profile_effect_manager.cpp \
    src/profile_renderer.cpp \
    src/matrix_animation_engine.cpp \
    src/pattern_registry.cpp \
    src/animation_controller.cpp \
    src/profile_sequence_manager.cpp \
    src/profile_sequence_runtime.cpp \
    src/profile_storage.cpp \
    src/profile_json.cpp \
    mod/logger.cpp \
    mod/config.cpp \
    mod/texture_loader.cpp \
    mod/music_player.cpp \
    mod/thirdparty/imgui/imgui.cpp \
    mod/thirdparty/imgui/imgui_draw.cpp \
    mod/thirdparty/imgui/imgui_tables.cpp \
    mod/thirdparty/imgui/imgui_widgets.cpp \
    plugin-sdk/renderware/imgui/imgui_impl_renderware.cpp \
    plugin-sdk/renderware/imgui/imgui_shared.cpp

LOCAL_CFLAGS += -O2 -DNDEBUG -std=c++17
LOCAL_CPPFLAGS += -Wall -Wextra -Wno-unused-parameter -fvisibility=hidden -fvisibility-inlines-hidden

ifeq ($(TARGET_ARCH_ABI),armeabi-v7a)
    LOCAL_CFLAGS += -mfloat-abi=softfp
endif

LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/plugin-sdk $(LOCAL_PATH)/mod/thirdparty

LOCAL_LDLIBS += -llog
LOCAL_LDFLAGS += -Wl,--exclude-libs,ALL

include $(BUILD_SHARED_LIBRARY)
