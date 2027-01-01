/* SetFileTime round-trip on a new file. C&C Remastered sets only the
 * creation time, closes the handle, then checks it on the next open.
 * Build with either i686-w64-mingw32-gcc or x86_64-w64-mingw32-gcc. */
#include <windows.h>
#include <stdio.h>

static FILETIME timestamp(ULONGLONG ticks)
{
    FILETIME ft = { (DWORD)ticks, (DWORD)(ticks >> 32) };
    return ft;
}

static int check(HANDLE file, const char *label, FILETIME c, FILETIME a, FILETIME m)
{
    FILETIME creation, access, modified;
    if (!GetFileTime(file, &creation, &access, &modified)) return 1;
    if (CompareFileTime(&creation, &c) || CompareFileTime(&access, &a) ||
        CompareFileTime(&modified, &m))
    {
        fprintf(stderr, "%s failed: creation=%d access=%d write=%d\n", label,
                (int)CompareFileTime(&creation, &c), (int)CompareFileTime(&access, &a),
                (int)CompareFileTime(&modified, &m));
        return 1;
    }
    return 0;
}

int main(void)
{
    WCHAR path[MAX_PATH], dir[MAX_PATH];
    FILETIME before, access, modified;
    FILETIME first = timestamp(132444736001234567ULL);
    FILETIME later = timestamp(132444772007654321ULL);
    FILETIME zero = {0}, omit = {0xffffffff, 0xffffffff};
    HANDLE file;
    int ret = 1;
    DWORD len = GetTempPathW(MAX_PATH, dir);

    if (!len || len >= MAX_PATH || !GetTempFileNameW(dir, L"wft", 0, path)) return 1;
    file = CreateFileW(path, GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE || !GetFileTime(file, &before, &access, &modified)) goto done;
    if (!SetFileTime(file, &first, NULL, NULL) ||
        check(file, "creation only", first, access, modified)) goto done;
    CloseHandle(file);
    file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE || check(file, "reopen", first, access, modified)) goto done;
    if (!SetFileTime(file, &later, NULL, NULL) ||
        check(file, "move forward", later, access, modified)) goto done;
    if (!SetFileTime(file, &first, &later, &modified) ||
        check(file, "three fields", first, later, modified)) goto done;
    if (!SetFileTime(file, &zero, &omit, &later) ||
        check(file, "write only", first, later, later)) goto done;
    if (!SetFileTime(file, &omit, &modified, NULL) ||
        check(file, "access only", first, modified, later)) goto done;
    CloseHandle(file);
    file = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE || SetFileTime(file, &later, NULL, NULL) ||
        GetLastError() != ERROR_ACCESS_DENIED || check(file, "read-only", first, modified, later)) goto done;
    ret = 0;
done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (!DeleteFileW(path)) return 1;
    if (!ret) puts("PASS: creation, reopen, move forward, distinct dates, omitted fields, read-only");
    return ret;
}
