#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define BUF_SIZE 8192

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

// checks if the input ip is a valid ip or no
static int valid_ip(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n > 45) return 0;
    for (size_t i = 0; i < n; i++)
        if (!isxdigit((unsigned char)s[i]) && s[i] != '.' && s[i] != ':')
            return 0;
    return 1;
}

// fetches the website for the IP's info and saves the reply text in "out"
// returns 1 on success, 0 on failure
static int fetch(const char *ip, char *out, size_t cap)
{
    wchar_t path[96] = L"/";
    int ok = 0;
    DWORD got = 0;
    size_t len = 0;

    if (ip[0])
        MultiByteToWideChar(CP_UTF8, 0, ip, -1, path + 1, 90);

    HINTERNET ses = WinHttpOpen(L"ipmap/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) return 0;
    HINTERNET con = WinHttpConnect(ses, L"ipwho.is", INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             WINHTTP_FLAG_SECURE) : NULL;

    if (!con) {
        printf("[debug] WinHttpConnect failed, error %lu\n", GetLastError());
    } else if (!req) {
        printf("[debug] WinHttpOpenRequest failed, error %lu\n", GetLastError());
    } else if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        printf("[debug] WinHttpSendRequest failed, error %lu\n", GetLastError());
    } else if (!WinHttpReceiveResponse(req, NULL)) {
        printf("[debug] WinHttpReceiveResponse failed, error %lu\n", GetLastError());
    } else {
        while (WinHttpReadData(req, out + len, (DWORD)(cap - 1 - len), &got) && got > 0) {
            len += got;
            if (len >= cap - 1) break;
        }
        out[len] = '\0';
        ok = len > 0;
    }

    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok;
}

// finds a field name in the reply and points to where its value starts
static const char *find_value(const char *json, const char *key)
{
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p == ' ' || *p == ':') p++;
    return p;
}

static int get_str(const char *json, const char *key, char *dst, size_t cap)
{
    const char *p = find_value(json, key);
    if (!p || *p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i < cap - 1) {
        if (*p == '\\' && p[1]) p++;
        dst[i++] = *p++;
    }
    dst[i] = '\0';
    return 1;
}

static int get_num(const char *json, const char *key, double *dst)
{
    const char *p = find_value(json, key);
    if (!p) return 0;
    char *end;
    *dst = strtod(p, &end);
    return end != p;
}

int main(int argc, char **argv)
{
    char ip[64] = "";
    char json[BUF_SIZE];

    SetConsoleOutputCP(CP_UTF8);

    if (argc > 1) {
        snprintf(ip, sizeof ip, "%s", argv[1]);
    } else {
        printf("Enter IP (empty = my own IP): ");
        if (!fgets(ip, sizeof ip, stdin)) return 1;
        ip[strcspn(ip, "\r\n")] = '\0';
    }

    if (ip[0] && !valid_ip(ip)) {
        printf("Invalid IP.\n");
        return 1;
    }

    if (!fetch(ip, json, sizeof json)) {
        printf("Could not reach the lookup service.\n");
        return 1;
    }

    if (!strstr(json, "\"success\":true") && !strstr(json, "\"success\": true")) {
        char msg[128] = "unknown error";
        get_str(json, "message", msg, sizeof msg);
        if (strstr(msg, "Reserved"))
            printf("This is a private (local) IP, it has no location.\n"
                   "Run without an IP to look up your public IP.\n");
        else
            printf("Lookup failed: %s\n", msg);
        return 1;
    }

    char found[64] = "", country[64] = "", region[64] = "", city[64] = "", isp[96] = "";
    double lat = 0, lon = 0;

    get_str(json, "ip", found, sizeof found);
    get_str(json, "country", country, sizeof country);
    get_str(json, "region", region, sizeof region);
    get_str(json, "city", city, sizeof city);
    get_str(json, "isp", isp, sizeof isp);

    if (!get_num(json, "latitude", &lat) || !get_num(json, "longitude", &lon)) {
        printf("No coordinates in the response.\n");
        return 1;
    }

    printf("\nIP:       %s\n", found);
    printf("Country:  %s\n", country);
    printf("Region:   %s\n", region);
    printf("City:     %s\n", city);
    printf("ISP:      %s\n", isp);
    printf("Position: %.4f, %.4f\n", lat, lon);
    printf("(IP location is approximate - usually city level)\n");

    char url[256];
    snprintf(url, sizeof url,
             "https://www.openstreetmap.org/?mlat=%.5f&mlon=%.5f#map=10/%.5f/%.5f",
             lat, lon, lat, lon);
    ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);

    return 0;
}aa