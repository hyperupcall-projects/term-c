#include <stdio.h>
#include <string.h>
#include <termc.h>

int main(void) {
    char *plain = termc_strip_ansi(TERMC_SGR_RED "termc" TERMC_SGR_FG_OFF, TERMC_NTS, NULL);
    int ok = plain && strcmp(plain, "termc") == 0 && termc_string_width(plain, TERMC_NTS, 0) == 5;
    printf("termc %s, Unicode %s: %s\n", termc_version(), termc_unicode_version(), ok ? "ok" : "broken");
    termc_free(plain);
    return !ok;
}
