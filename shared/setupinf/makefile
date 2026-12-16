#
# Makefile for setupinf lib
#

DESCRIPTION     = SETUP.INF parser
TARGET_CLASS    = LIBRARY
TARGET_SUBCLASS = STATIC
LICENSE         = BSD-3-clause


!ifndef TARGETBLD
#DEST = host$(SEP)$(%HOST)$(SEP)os2tk45$(SEP)bin
SRCDIR  = $(MYDIR)
!else
TARGET_API = DOS
ADD_COPT = -bt=dos
#DEST = os2tk45$(SEP)bin
SRCDIR  = $(MYDIR)..$(SEP)..$(SEP)setupinf$(SEP)
!endif


ADD_COPT = -I=$(SRCDIR)..$(SEP)..$(SEP)include

!include $(%ROOT)tools/mk/build.mk

.c: $(SRCDIR)

.h: $(SRCDIR)
