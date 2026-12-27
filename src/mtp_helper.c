/* mtp_helper.c — lists the Music folder of an Android phone (winamp-mtp)
 *
 *   winamp-mtp <bus> <device>
 *
 * A program of its own, so that a phone that stops answering cannot freeze the
 * player. It only reads: no call here sends, renames or deletes anything.
 * It writes one JSON object per line: the storage, each file, then {"done":true}.
 * Any failure ends with {"error":"..."} in its place, also half-way.
 */
#include <libmtp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_DEPTH 32

static void put_text(const char *text) {
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p; p++) {
        if (*p == '"' || *p == '\\') printf("\\%c", *p);
        else if (*p < 0x20) printf("\\u%04x", *p);
        else putchar(*p);
    }
    putchar('"');
}

static int fail(const char *message) {
    fputs("{\"error\":", stdout);
    put_text(message);
    fputs("}\n", stdout);
    return 1;
}

static int is_music(const LIBMTP_file_t *file) {
    return file->filetype == LIBMTP_FILETYPE_FOLDER && file->filename && strcasecmp(file->filename, "Music") == 0;
}

/* An empty folder and one that could not be read both come back as NULL. */
static LIBMTP_file_t *read_folder(LIBMTP_mtpdevice_t *phone, uint32_t storage, uint32_t folder, int *failed) {
    LIBMTP_Clear_Errorstack(phone);
    LIBMTP_file_t *files = LIBMTP_Get_Files_And_Folders(phone, storage, folder);
    if (!files && LIBMTP_Get_Errorstack(phone)) *failed = 1;
    return files;
}

static void free_files(LIBMTP_file_t *file) {
    while (file) {
        LIBMTP_file_t *next = file->next;
        LIBMTP_destroy_file_t(file);
        file = next;
    }
}

static int list_folder(LIBMTP_mtpdevice_t *phone, uint32_t storage, uint32_t folder, const char *below, int depth) {
    int failed = 0;
    LIBMTP_file_t *files = read_folder(phone, storage, folder, &failed);
    for (LIBMTP_file_t *file = files; file && !failed; file = file->next) {
        if (!file->filename || !file->filename[0]) continue;
        size_t size = strlen(below) + strlen(file->filename) + 2;
        char *path = malloc(size);
        if (!path) { failed = 1; break; }
        snprintf(path, size, "%s%s%s", below, below[0] ? "/" : "", file->filename);
        if (file->filetype == LIBMTP_FILETYPE_FOLDER) {
            if (depth < MAX_DEPTH) failed = list_folder(phone, storage, file->item_id, path, depth + 1);
        } else {
            fputs("{\"path\":", stdout);
            put_text(path);
            printf(",\"size\":%llu}\n", (unsigned long long)file->filesize);
        }
        free(path);
    }
    free_files(files);
    fflush(stdout);
    return failed;
}

static int list_phone(LIBMTP_mtpdevice_t *phone) {
    if (LIBMTP_Get_Storage(phone, LIBMTP_STORAGE_SORTBY_NOTSORTED) != 0 || !phone->storage)
        return fail("The phone shows no storage. Unlock it, and set its USB mode to File transfer");
    for (LIBMTP_devicestorage_t *storage = phone->storage; storage; storage = storage->next) {
        int failed = 0;
        uint32_t music = 0;
        LIBMTP_file_t *root = read_folder(phone, storage->id, LIBMTP_FILES_AND_FOLDERS_ROOT, &failed);
        for (LIBMTP_file_t *file = root; file && !music; file = file->next)
            if (is_music(file)) music = file->item_id;
        free_files(root);
        if (failed) return fail("The phone's storage could not be read");
        if (!music) continue;
        char *name = LIBMTP_Get_Friendlyname(phone);
        fputs("{\"storage\":", stdout);
        put_text(storage->StorageDescription);
        fputs(",\"name\":", stdout);
        put_text(name);
        printf(",\"capacity\":%llu,\"free\":%llu}\n", (unsigned long long)storage->MaxCapacity,
               (unsigned long long)storage->FreeSpaceInBytes);
        free(name);
        if (list_folder(phone, storage->id, music, "", 0))
            return fail("Part of the phone's Music folder could not be read");
        puts("{\"done\":true}");
        return 0;
    }
    return fail("There is no Music folder on the phone");
}

int main(int argc, char **argv) {
    if (argc != 3) return fail("usage: winamp-mtp <bus> <device>");
    const unsigned long bus = strtoul(argv[1], NULL, 10), device = strtoul(argv[2], NULL, 10);
    LIBMTP_Init();
    LIBMTP_raw_device_t *found = NULL;
    int count = 0;
    const LIBMTP_error_number_t error = LIBMTP_Detect_Raw_Devices(&found, &count);
    if (error != LIBMTP_ERROR_NONE && error != LIBMTP_ERROR_NO_DEVICE_ATTACHED)
        return fail("The USB ports could not be searched");
    int result = -1;
    for (int i = 0; i < count && result < 0; i++) {
        if (found[i].bus_location != bus || found[i].devnum != device) continue;
        LIBMTP_mtpdevice_t *phone = LIBMTP_Open_Raw_Device_Uncached(&found[i]);
        if (!phone) {
            result = fail("The phone could not be opened. Another program may be using it, or it is locked");
            break;
        }
        result = list_phone(phone);
        LIBMTP_Release_Device(phone);
    }
    free(found);
    return result < 0 ? fail("The phone is no longer connected") : result;
}
