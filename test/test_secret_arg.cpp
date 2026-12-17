// Saitama — SecretArg unit tests (host-side, no Arduino)
// Copyright 2026 Saitama — GPL-3.0-or-later
//
// Build and run on a desktop:
//   c++ -std=c++14 test/test_secret_arg.cpp -o /tmp/sa && /tmp/sa

#include "../src/utils/SecretArg.h"
#include <cstdio>
#include <string>

using ops::secretarg::offset;

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

// What ScreenTerminal::tickSerial() sends back while `typed` is entered and
// Enter is pressed: one echo per character, then the line echo.
static std::string serialEcho(const char* typed)
{
    char buf[256];
    int len = 0;
    std::string out;
    for (const char* c = typed; *c; c++) {
        buf[len] = '\0';
        bool hide = offset(buf) >= 0;
        buf[len++] = *c;
        out += hide ? '*' : *c;
    }
    buf[len] = '\0';
    out += "\n> ";
    int secret = offset(buf);
    if (secret >= 0 && buf[secret]) { out.append(buf, secret); out += " [hidden]"; }
    else out += buf;
    return out;
}

static bool leaks(const char* typed, const char* secret)
{
    return serialEcho(typed).find(secret) != std::string::npos;
}

int main()
{
    CHECK(offset("set storagepw abc") == 13);
    CHECK(offset("set storagepw") == 13);
    CHECK(offset("/set storagepw x") == 14);
    CHECK(offset("  set   storagepw x") == 17);
    CHECK(offset("set storagepwX") == 13);       // missing space: still hidden
    CHECK(offset("get storagepw") == -1);
    CHECK(offset("set name habi") == -1);
    CHECK(offset("set storagep") == -1);
    CHECK(offset("setstoragepw x") == -1);
    CHECK(offset("") == -1);

    CHECK(serialEcho("set storagepw Secret123") == "set storagepw**********\n> set storagepw [hidden]");
    CHECK(serialEcho("set name habi/d") == "set name habi/d\n> set name habi/d");
    CHECK(serialEcho("set storagepw") == "set storagepw\n> set storagepw");

    CHECK(!leaks("set storagepw Secret123", "Secret123"));
    CHECK(!leaks("/set  storagepw  oldPass1 newPass2", "oldPass1"));
    CHECK(!leaks("/set  storagepw  oldPass1 newPass2", "newPass2"));
    CHECK(!leaks("  set storagepw Secret123", "Secret123"));
    CHECK(!leaks("set storagepwSecret123", "Secret123"));

    if (s_fail == 0) printf("All SecretArg tests passed.\n");
    return s_fail ? 1 : 0;
}
