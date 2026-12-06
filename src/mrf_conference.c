#include <stdio.h>
#include <string.h>
#include "mrf_sip.h"
#include "mrf_conference.h"

/* Only [A-Za-z0-9_-]: blocks the conference app's "+pin+flags{...}" / "@profile" / ${} syntax. */
static int name_ok(const char *s) {
    if (!*s) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-')) return 0;
    return 1;
}

int mrf_conf_profile_allowed(const char *profile, const char *allowlist) {
    if (!allowlist || !*allowlist) return 1;
    if (!profile || !*profile) return 0;
    size_t plen = strlen(profile);
    for (const char *p = allowlist; *p; ) {
        p += strspn(p, " \t,");
        size_t n = strcspn(p, ", \t");
        if (n == plen && strncmp(p, profile, n) == 0) return 1;
        p += n;
    }
    return 0;
}

int mrf_conf_parse_uri(const char *uri, mrf_conf_params_t *out_params) {
    if (!uri || !out_params) return -1;
    if (strncmp(uri, "sip:conf=", 9) && strncmp(uri, "sip:conf@", 9)) return -1;   /* not an announcement/dialog URI with a stray conf= */

    memset(out_params, 0, sizeof(*out_params));
    strcpy(out_params->profile_name, "default");

    int pr = mrf_uri_get_param(uri, "profile", ";?&", out_params->profile_name, sizeof(out_params->profile_name));
    if (pr < 0 || (pr == 0 && !name_ok(out_params->profile_name))) return -1;

    int cr = mrf_uri_get_param(uri, "conf", ";@?&", out_params->room_id, sizeof(out_params->room_id));
    if (cr == 0) return name_ok(out_params->room_id) ? 0 : -1;
    if (cr < 0) return -1;

    if (strncmp(uri, "sip:conf@", 9) == 0) {
        strcpy(out_params->room_id, "default_room");
        return 0;
    }
    return -1;
}
