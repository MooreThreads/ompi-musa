# -*- shell-script -*-
#
# Copyright (c) 2025      Moore Threads Technology Co., Ltd.
#                         All rights reserved.
# $COPYRIGHT$
#
# Additional copyrights may follow
#
# $HEADER$
#

# OMPI_MPIEXT_musa_CONFIG([action-if-found], [action-if-not-found])
# -----------------------------------------------------------
AC_DEFUN([OMPI_MPIEXT_musa_CONFIG],[
    AC_CONFIG_FILES([ompi/mpiext/musa/Makefile])
    AC_CONFIG_FILES([ompi/mpiext/musa/c/Makefile])
    AC_CONFIG_HEADERS([ompi/mpiext/musa/c/mpiext_musa_c.h])

    AC_DEFINE_UNQUOTED([MPIX_MUSA_AWARE_SUPPORT],[$MUSA_SUPPORT],
                       [Macro that is set to 1 when MUSA-aware support is configured in and 0 when it is not])

    AS_IF([test "$ENABLE_musa" = "1" || \
           test "$ENABLE_EXT_ALL" = "1"],
          [$1],
          [$2])
])
