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

AC_DEFUN([MCA_opal_accelerator_musa_CONFIG],[

    AC_CONFIG_FILES([opal/mca/accelerator/musa/Makefile])

    OPAL_CHECK_MUSA([accelerator_musa])

    AS_IF([test "x$MUSA_SUPPORT" = "x1"],
          [$1],
          [$2])

    AC_SUBST([accelerator_musa_CPPFLAGS])
    AC_SUBST([accelerator_musa_LDFLAGS])
    AC_SUBST([accelerator_musa_LIBS])

])dnl
