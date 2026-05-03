#
# Copyright (c) 2025      Moore Threads Technology Co., Ltd.
#                         All rights reserved.
# $COPYRIGHT$
#
# Additional copyrights may follow
#
# $HEADER$
#

AM_CPPFLAGS = -DOMPI_PROFILE_LAYER=0 -DOMPI_COMPILING_FORTRAN_WRAPPERS=1

noinst_LTLIBRARIES = libmpiext_musa_c.la

ompidir = $(ompiincludedir)/mpiext

nodist_ompi_HEADERS = mpiext_musa_c.h

libmpiext_musa_c_la_SOURCES = \
        $(ompi_HEADERS) \
        mpiext_musa.c
libmpiext_musa_c_la_LDFLAGS = -module -avoid-version
