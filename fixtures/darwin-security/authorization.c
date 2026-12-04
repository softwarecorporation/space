#include <Security/Authorization.h>
#include <stdio.h>

int main(void) {
    AuthorizationRef first = NULL, second = NULL;
    const AuthorizationFlags defaults = kAuthorizationFlagDefaults;
    if (AuthorizationCreate(NULL, NULL, defaults, &first) != errAuthorizationSuccess || !first) return 1;
    if (AuthorizationCreate(NULL, NULL, defaults, &second) != errAuthorizationSuccess ||
        !second || second == first) return 2;

    const AuthorizationRights empty = {0, NULL};
    if (AuthorizationCopyRights(first, &empty, NULL, defaults, NULL) != errAuthorizationSuccess) return 3;

    AuthorizationItem admin = {"system.privilege.admin", 0, NULL, 0};
    AuthorizationRights requested = {1, &admin};
    const AuthorizationFlags extend = kAuthorizationFlagExtendRights | kAuthorizationFlagInteractionAllowed;
    AuthorizationRights *granted = &requested;
    if (AuthorizationCopyRights(first, &requested, NULL, extend, &granted) != errAuthorizationDenied || granted) return 4;

    char *args[] = {NULL};
    FILE sentinel;
    FILE *pipe = &sentinel;
    if (AuthorizationExecuteWithPrivileges(first, "/usr/bin/true", defaults, args, &pipe) != errAuthorizationDenied || pipe) return 5;

    if (AuthorizationFree(first, defaults) != errAuthorizationSuccess) return 6;
    if (AuthorizationCopyRights(first, &empty, NULL, defaults, NULL) != errAuthorizationInvalidRef) return 7;
    if (AuthorizationCopyRights(second, &empty, NULL, defaults, NULL) != errAuthorizationSuccess) return 8;
    if (AuthorizationFree(second, defaults) != errAuthorizationSuccess) return 9;
    if (AuthorizationFree(second, defaults) != errAuthorizationInvalidRef) return 10;

    return puts("Security Authorization: PASS") < 0 ? 11 : 0;
}
