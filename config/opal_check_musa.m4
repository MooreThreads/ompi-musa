dnl -*- autoconf -*-
dnl
dnl Copyright (c) 2025      Moore Threads Technology Co., Ltd.
dnl                         All rights reserved.
dnl $COPYRIGHT$
dnl
dnl Additional copyrights may follow
dnl
dnl $HEADER$
dnl


# OPAL_CHECK_MUSA(prefix, [action-if-found], [action-if-not-found])
# --------------------------------------------------------
# check if MUSA support can be found.  sets prefix_{CPPFLAGS,
# LDFLAGS, LIBS} as needed and runs action-if-found if there is
# support, otherwise executes action-if-not-found

AC_DEFUN([OPAL_CHECK_MUSA],[
OPAL_VAR_SCOPE_PUSH([musa_save_CPPFLAGS musa_save_LDFLAGS musa_save_LIBS])

musa_save_CPPFLAGS="$CPPFLAGS"
musa_save_LDFLAGS="$LDFLAGS"
musa_save_LIBS="$LIBS"

AC_ARG_WITH([musa],
            [AS_HELP_STRING([--with-musa(=DIR)],
            [Build MUSA support, optionally adding DIR/include])])
AC_MSG_CHECKING([if --with-musa is set])

AC_ARG_WITH([musa-libdir],
            [AS_HELP_STRING([--with-musa-libdir=DIR],
                            [Search for MUSA libraries in DIR])],
            [],
            [AS_IF([test -d "$with_musa"],
             [with_musa_libdir=$(dirname $(find -H $with_musa -name libmusa.so 2> /dev/null | head -n 1) 2> /dev/null)],
             [with_musa_libdir=$(dirname $(find -H /usr/local/musa -name libmusa.so 2> /dev/null) 2> /dev/null | head -n 1)
              dnl Also check system lib path
              AS_IF([test -z "$with_musa_libdir"],
                    [with_musa_libdir=$(dirname $(find -H /usr/lib/x86_64-linux-gnu -name libmusa.so 2> /dev/null | head -n 1) 2> /dev/null)])])
            ])

AS_IF([test "$with_musa" = "no" || test "x$with_musa" = "x"],
      [opal_check_musa_happy="no"
       AC_MSG_RESULT([not set (--with-musa=$with_musa)])],
      [AS_IF([test "$with_musa" = "yes"],
             [AS_IF([test "x`ls /usr/local/musa/include/musa.h 2> /dev/null`" = "x"],
                    [AC_MSG_RESULT([not found in standard location])
                     AC_MSG_WARN([Expected file /usr/local/musa/include/musa.h not found])
                     AC_MSG_ERROR([Cannot continue])],
                    [AC_MSG_RESULT([found])
                     opal_check_musa_happy=yes
                     opal_musa_incdir=/usr/local/musa/include])],
             [AS_IF([test ! -d "$with_musa"],
                    [AC_MSG_RESULT([not found])
                     AC_MSG_WARN([Directory $with_musa not found])
                     AC_MSG_ERROR([Cannot continue])],
                    [AS_IF([test "x`ls $with_musa/include/musa.h 2> /dev/null`" = "x"],
                           [AS_IF([test "x`ls $with_musa/musa.h 2> /dev/null`" = "x"],
                                  [AC_MSG_RESULT([not found])
                                   AC_MSG_WARN([Could not find musa.h in $with_musa/include or $with_musa])
                                   AC_MSG_ERROR([Cannot continue])],
                                  [opal_check_musa_happy=yes
                                   opal_musa_incdir=$with_musa
                                   AC_MSG_RESULT([found ($with_musa/musa.h)])])],
                           [opal_check_musa_happy=yes
                            opal_musa_incdir="$with_musa/include"
                            AC_MSG_RESULT([found ($opal_musa_incdir/musa.h)])])])])])

AS_IF([test "$opal_check_musa_happy" = "yes"],
    [OAC_CHECK_PACKAGE([musa],
                       [$1],
                       [musa.h],
                       [musa],
                       [muMemFree],
                       [opal_check_musa_happy="yes"],
                       [opal_check_musa_happy="no"])],
    [])

# We require MUSA IPC support
AS_IF([test "$opal_check_musa_happy" = "yes"],
    [AC_CHECK_MEMBER([struct MUipcMemHandle_st.reserved],
        [],
        [AC_MSG_ERROR([Cannot continue because MUSA IPC support is required])],
        [#include <$opal_musa_incdir/musa.h>])],
    [])

# Check for VMM support (MU_MEM_LOCATION_TYPE_HOST_NUMA)
AS_IF([test "$opal_check_musa_happy"="yes"],
    [AC_CHECK_DECL([MU_MEM_LOCATION_TYPE_HOST_NUMA], [MUSA_VMM_SUPPORT=1], [MUSA_VMM_SUPPORT=0],
        [#include <$opal_musa_incdir/musa.h>])],
    [])

# Check for SYNC_MEMOPS support
AS_IF([test "$opal_check_musa_happy" = "yes"],
    [AC_CHECK_DECL([MU_POINTER_ATTRIBUTE_SYNC_MEMOPS], [MUSA_SYNC_MEMOPS=1], [MUSA_SYNC_MEMOPS=0],
        [#include <$opal_musa_incdir/musa.h>])],
    [])

# Check for muPointerGetAttributes support
AS_IF([test "$opal_check_musa_happy" = "yes"],
    [AC_CHECK_DECL([muPointerGetAttributes], [MUSA_GET_ATTRIBUTES=1], [MUSA_GET_ATTRIBUTES=0],
        [#include <$opal_musa_incdir/musa.h>])],
    [])

AC_MSG_CHECKING([if have musa support])
if test "$opal_check_musa_happy" = "yes"; then
    AC_MSG_RESULT([yes (-I$opal_musa_incdir)])
    MUSA_SUPPORT=1
    OMPI_HAVE_ACCELERATOR_SUPPORT=1
    common_musa_CPPFLAGS="-I$opal_musa_incdir"
    AC_SUBST([common_musa_CPPFLAGS])
else
    AC_MSG_RESULT([no])
    MUSA_SUPPORT=0
fi

OPAL_SUMMARY_ADD([Accelerators], [MUSA support], [], [$opal_check_musa_happy])

AM_CONDITIONAL([OPAL_musa_support], [test "x$MUSA_SUPPORT" = "x1"])
AC_DEFINE_UNQUOTED([OPAL_MUSA_SUPPORT],$MUSA_SUPPORT,
                   [Whether we want MUSA device pointer support])

AM_CONDITIONAL([OPAL_musa_vmm_support], [test "x$MUSA_VMM_SUPPORT" = "x1"])
AC_DEFINE_UNQUOTED([OPAL_MUSA_VMM_SUPPORT],$MUSA_VMM_SUPPORT,
                   [Whether we have MU_MEM_LOCATION_TYPE_HOST_NUMA support available])

AM_CONDITIONAL([OPAL_musa_sync_memops], [test "x$MUSA_SYNC_MEMOPS" = "x1"])
AC_DEFINE_UNQUOTED([OPAL_MUSA_SYNC_MEMOPS],$MUSA_SYNC_MEMOPS,
                   [Whether we have MUSA MU_POINTER_ATTRIBUTE_SYNC_MEMOPS support available])

AM_CONDITIONAL([OPAL_musa_get_attributes], [test "x$MUSA_GET_ATTRIBUTES" = "x1"])
AC_DEFINE_UNQUOTED([OPAL_MUSA_GET_ATTRIBUTES],$MUSA_GET_ATTRIBUTES,
                   [Whether we have MUSA muPointerGetAttributes function available])

CPPFLAGS=${musa_save_CPPFLAGS}
LDFLAGS=${musa_save_LDFLAGS}
LIBS=${musa_save_LIBS}
OPAL_VAR_SCOPE_POP
])
