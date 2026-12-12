#include <asl.h>
#include <string.h>

int main(void) {
    char name[] = "Updater", text[] = "100% ready";
    asl_object_t client = asl_open(name, "org.example", ASL_OPT_NO_DELAY | ASL_OPT_STDERR);
    asl_object_t msg = asl_new(ASL_TYPE_MSG);
    if (!client || !msg || asl_set(msg, ASL_KEY_MSG, text)) return 1;
    name[0] = text[0] = 'X';
    const char *saved = asl_get(msg, ASL_KEY_MSG);
    if (!saved || strcmp(saved, "100% ready") || asl_set(msg, ASL_KEY_MSG, saved)) return 2;
    if (asl_set(msg, ASL_KEY_LEVEL, "3") || asl_send(client, msg)) return 3;
    if (asl_set(msg, ASL_KEY_LEVEL, "7") || asl_send(client, msg)) return 4;
    if (asl_set(msg, ASL_KEY_LEVEL, "4") || asl_set(msg, ASL_KEY_MSG, "retry") ||
        asl_set(msg, ASL_KEY_SENDER, "Worker") || asl_send(client, msg)) return 5;
    asl_free(msg);
    asl_close(client);
    for (unsigned i = 0; i < 512; ++i) {
        msg = asl_new(ASL_TYPE_MSG);
        if (!msg || asl_set(msg, ASL_KEY_MSG, "again")) return 6;
        asl_release(msg);
    }
    return 0;
}
