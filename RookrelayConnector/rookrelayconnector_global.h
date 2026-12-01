#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ROOKRELAYCONNECTOR_LIB)
#  define ROOKRELAYCONNECTOR_EXPORT Q_DECL_EXPORT
# else
#  define ROOKRELAYCONNECTOR_EXPORT Q_DECL_IMPORT
# endif
#else
# define ROOKRELAYCONNECTOR_EXPORT
#endif
