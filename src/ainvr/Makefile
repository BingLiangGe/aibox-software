CUR_PATH		    := $(shell pwd)
HOME_PATH		    := $(abspath $(CUR_PATH)../../..)

include $(HOME_PATH)/build/color.mk
include $(HOME_PATH)/build/config.mak

PRJ_OUT_HOME        := $(PRJ_OUT_PATH)/$(PROJECT)
OBJ_OUT_PATH        := $(PRJ_OUT_HOME)/objs
MSP_OUT_PATH        := $(OUT_PATH)
SRC_PATH            := $(CUR_PATH)
SRC_RELATIVE_PATH   := $(subst $(HOME_PATH)/,,$(SRC_PATH))
TARGET_OUT_PATH     := $(OBJ_OUT_PATH)/$(SRC_RELATIVE_PATH)
ROOTFS_TARGET_PATH  := $(MSP_OUT_PATH)
AINVR_BIN_PATH      := $(HOME_PATH)/src/ainvr/bin

QT_PATH             := $(HOME_PATH)/third_party/qt-5.15.7/bin

################################################################################
# build
################################################################################

.PHONY : all clean install
all: install
	@echo -e $(GREEN)"\nBuild $@ success!!\n"  $(DONE)

install: default
	@echo -e $(GREEN)"\nInstall $@ success!!\n"  $(DONE)

clean:
ifneq ($(wildcard Makefile.qt),)
	$(VERB) $(MAKE) -f Makefile.qt clean
	$(VERB) $(RM) -rf $(CUR_PATH)/Makefile.qt
endif
	$(VERB) $(RM) -rf $(ROOTFS_TARGET_PATH)/ainvr
	$(VERB) $(RM) -rf $(CUR_PATH)/build
	$(VERB) $(RM) -rf $(CUR_PATH)/.qmake.stash

default:
	@echo -e $(GREEN)"Build $@ ..."  $(DONE)
	$(VERB) $(MKDIR) $(ROOTFS_TARGET_PATH)/ainvr
	$(VERB) $(CP) -rf $(AINVR_BIN_PATH)/* $(ROOTFS_TARGET_PATH)/ainvr/
ifeq ($(debug), yes)
#   jira9258:
#        The reason why left button event is missed in eventFilter of debug compile is still unknown.
#        Considing stability, disable debug compile as a WR.
#        Debug by gdb, please restore options: CONFIG+=debug QMAKE_CFLAGS+="-O0 -ggdb3"
#	$(VERB) $(QT_PATH)/qmake -o Makefile.qt $(SRC_PATH)/ainvr.pro CONFIG+=debug QMAKE_CFLAGS+="-O0 -ggdb3"
#   $(VERB) $(MAKE) -f Makefile.qt
#	$(VERB) $(CP) $(CUR_PATH)/build/debug/ainvr $(ROOTFS_TARGET_PATH)/ainvr/
	$(VERB) $(QT_PATH)/qmake -o Makefile.qt $(SRC_PATH)/ainvr.pro CONFIG+=release
	$(VERB) $(MAKE) -f Makefile.qt
#	$(VERB) $(CP) $(CUR_PATH)/build/release/ainvr $(ROOTFS_TARGET_PATH)/ainvr/
else
	$(VERB) $(QT_PATH)/qmake -o Makefile.qt $(SRC_PATH)/ainvr.pro CONFIG+=release
	$(VERB) $(MAKE) -f Makefile.qt
#	$(VERB) $(CP) $(CUR_PATH)/build/release/ainvr $(ROOTFS_TARGET_PATH)/ainvr/
endif


export ROOTFS_TARGET_PATH