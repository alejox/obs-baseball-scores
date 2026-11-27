#include "core/version.hpp"

#ifndef DSCORE_VERSION
#error "DSCORE_VERSION must be defined by the build"
#endif

namespace dscore {

const char *core_version()
{
	return DSCORE_VERSION;
}

} // namespace dscore
