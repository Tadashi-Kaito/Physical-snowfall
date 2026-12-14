LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := PhysicalSnow
LOCAL_CPP_EXTENSION := .cpp
LOCAL_SRC_FILES := main.cpp \
                   src/snow_gui.cpp \
                   src/snow_core.cpp \
                   mod/logger.cpp \
                   mod/texture_loader.cpp \
                   plugin-sdk/renderware/imgui/imgui_impl_renderware.cpp \
                   plugin-sdk/renderware/imgui/imgui_shared.cpp \
                   mod/thirdparty/imgui/imgui.cpp \
                   mod/thirdparty/imgui/imgui_draw.cpp \
                   mod/thirdparty/imgui/imgui_tables.cpp \
                   mod/thirdparty/imgui/imgui_widgets.cpp
LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Wno-unused-parameter -fvisibility=hidden -fvisibility-inlines-hidden
LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/plugin-sdk $(LOCAL_PATH)/mod/thirdparty
LOCAL_LDLIBS += -llog
LOCAL_LDFLAGS += -Wl,--exclude-libs,ALL
include $(BUILD_SHARED_LIBRARY)
