ARCHS = arm64 arm64e
TARGET = iphone:clang:latest:15.0
INSTALL_TARGET_PROCESSES = FreeFire

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = ffesp
ffesp_FILES = Tweak.xm ff_game.cpp FFOverlay.mm
ffesp_CFLAGS = -std=c++17 -fobjc-arc
ffesp_FRAMEWORKS = UIKit Foundation QuartzCore
ffesp_LDFLAGS = -ldl

include $(THEOS_MAKE_PATH)/tweak.mk

after-install::
	install.exec "killall -9 FreeFire || true"
