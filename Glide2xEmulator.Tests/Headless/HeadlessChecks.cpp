#include <stdio.h>
#include <string.h>

#include "HeadlessChecks.h"

static int RunOne(const char* strName)
{
    if (strcmp(strName, "shader") == 0) {
        return RunShaderChecks() != 0;
    }
    if (strcmp(strName, "uav") == 0) {
        return RunUavChecks() != 0;
    }
    if (strcmp(strName, "draw") == 0) {
        return RunDrawCheck() != 0;
    }
    if (strcmp(strName, "tex") == 0) {
        return RunTexCheck() != 0;
    }
    if (strcmp(strName, "smoke") == 0) {
        return RunHeadlessSmokeTest(0, nullptr) != 0;
    }
    if (strcmp(strName, "read") == 0) {
        return RunReadCheck() != 0;
    }
    if (strcmp(strName, "lfbformat") == 0) {
        return RunLfbFormatCheck() != 0;
    }
    if (strcmp(strName, "swap") == 0) {
        return RunSwapCheck() != 0;
    }
    if (strcmp(strName, "clearclip") == 0) {
        return RunClearClipCheck() != 0;
    }
    if (strcmp(strName, "console") == 0) {
        return RunConsoleCheck() != 0;
    }
    if (strcmp(strName, "profile") == 0) {
        return RunProfileCheck() != 0;
    }
    if (strcmp(strName, "scissor") == 0) {
        return RunScissorCheck() != 0;
    }
    if (strcmp(strName, "window") == 0) {
        return RunWindowOpenCheck() != 0;
    }
    if (strcmp(strName, "windowstretch") == 0) {
        return RunWindowStretchCheck() != 0;
    }
    if (strcmp(strName, "windowtitle") == 0) {
        return RunWindowTitleCheck() != 0;
    }
    if (strcmp(strName, "altenter") == 0) {
        return RunAltEnterCheck() != 0;
    }
    if (strcmp(strName, "cursor") == 0) {
        return RunCursorCheck() != 0;
    }
    if (strcmp(strName, "premode") == 0) {
        return RunPreModeCheck() != 0;
    }
    if (strcmp(strName, "decode") == 0) {
        return RunDecodeBenchmark() != 0;
    }
    if (strcmp(strName, "layout") == 0) {
        return RunDecodeLayoutCheck() != 0;
    }
    if (strcmp(strName, "scanout") == 0) {
        return RunScanOutCheck() != 0;
    }
    if (strcmp(strName, "aspect") == 0) {
        return RunScanOutAspectCheck() != 0;
    }
    if (strcmp(strName, "modeswitch") == 0) {
        return RunModeSwitchCheck() != 0;
    }
    if (strcmp(strName, "thumbchain") == 0) {
        return RunThumbnailChainCheck() != 0;
    }
    if (strcmp(strName, "chainrecycle") == 0) {
        return RunChainRecycleCheck() != 0;
    }
    if (strcmp(strName, "defaults") == 0) {
        return RunDefaultsCheck() != 0;
    }

    printf("unknown check '%s'; expected shader, uav, draw, tex, smoke, read, lfbformat, swap, clearclip, "
        "console, profile, scissor, window, windowstretch, windowtitle, altenter, cursor, decode, layout, scanout, aspect, modeswitch, thumbchain, chainrecycle, "
        "defaults or all\n", strName);
    return 1;
}

int main(int argc, char* argv[])
{
    int fFailed = 0;

    setvbuf(stdout, nullptr, _IONBF, 0);

    if (argc < 2) {
        printf("usage: HeadlessChecks.exe [shader] [uav] [draw] [tex] [smoke] [read] [lfbformat] [swap] [console] [profile] [scissor] [window] [windowstretch] [windowtitle] [altenter] [cursor] [decode] [layout] [scanout] [aspect] [modeswitch] | all\n");
        printf("usage: HeadlessChecks.exe runs one check per process for the checks that read the scan-out destination (scanout, aspect, modeswitch); the windowed checks (window, windowstretch, windowtitle, modeswitch, altenter, cursor) open a window and are not part of `all`.\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "all") == 0) {
            fFailed |= RunOne("shader");
            fFailed |= RunOne("uav");
            fFailed |= RunOne("draw");
            fFailed |= RunOne("tex");
            fFailed |= RunOne("smoke");
            fFailed |= RunOne("read");
            fFailed |= RunOne("lfbformat");
            fFailed |= RunOne("swap");
            fFailed |= RunOne("clearclip");
            fFailed |= RunOne("console");
            fFailed |= RunOne("profile");
            fFailed |= RunOne("scissor");
            fFailed |= RunOne("layout");
            fFailed |= RunOne("scanout");
            fFailed |= RunOne("aspect");
            fFailed |= RunOne("thumbchain");
            fFailed |= RunOne("chainrecycle");
            fFailed |= RunOne("defaults");
            break;
        }
        fFailed |= RunOne(argv[i]);
    }

    return fFailed;
}
