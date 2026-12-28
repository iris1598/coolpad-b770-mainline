// SPDX-License-Identifier: MIT
/*
 * LD_PRELOAD shim for gsd-power on Coolpad B770.
 *
 * Keeps gnome-settings-daemon's built-in ALS controller from fighting
 * /usr/local/bin/b770-auto-brightness (which reads the LTR-559 behind the
 * phone's dark cover glass with a custom curve and idle-dim guard), while
 * still allowing the Phosh UI toggle to update the GSettings key.
 */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <string.h>

typedef int (*g_settings_get_boolean_fn)(void *settings, const char *key);

int g_settings_get_boolean(void *settings, const char *key)
{
	static g_settings_get_boolean_fn real_fn;

	if (!real_fn)
		real_fn = (g_settings_get_boolean_fn)dlsym(RTLD_NEXT, "g_settings_get_boolean");

	if (key && strcmp(key, "ambient-enabled") == 0)
		return 0;

	return real_fn(settings, key);
}
