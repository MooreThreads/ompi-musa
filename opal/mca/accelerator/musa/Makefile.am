#
# Copyright (c) 2025      Moore Threads Technology Co., Ltd.
#                         All rights reserved.
# $COPYRIGHT$
#
# Additional copyrights may follow
#
# $HEADER$
#


AM_CPPFLAGS = $(common_musa_CPPFLAGS)
EXTRA_DIST = help-accelerator-musa.txt
sources = \
        accelerator_musa.h \
        accelerator_musa_component.c \
        accelerator_musa.c

# Make the output library in this directory, and name it either
# mca_<type>_<name>.la (for DSO builds) or libmca_<type>_<name>.la
# (for static builds).

if MCA_BUILD_opal_accelerator_musa_DSO
component_noinst =
component_install = mca_accelerator_musa.la
else
component_noinst = libmca_accelerator_musa.la
component_install =
endif

mcacomponentdir = $(opallibdir)
mcacomponent_LTLIBRARIES = $(component_install)

mca_accelerator_musa_la_SOURCES = $(sources)
mca_accelerator_musa_la_LDFLAGS = -module -avoid-version $(accelerator_musa_LDFLAGS)
mca_accelerator_musa_la_LIBADD = $(top_builddir)/opal/lib@OPAL_LIB_NAME@.la \
        $(accelerator_musa_LIBS)

noinst_LTLIBRARIES = $(component_noinst)
libmca_accelerator_musa_la_SOURCES =$(sources)
libmca_accelerator_musa_la_LDFLAGS = -module -avoid-version $(accelerator_musa_LDFLAGS)
libmca_accelerator_musa_la_LIBADD = $(accelerator_musa_LIBS)
