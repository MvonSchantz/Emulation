#pragma once

int RunShaderChecks();

int RunUavChecks();

int RunDrawCheck();

int RunTexCheck();

int RunHeadlessSmokeTest(int argc, char* argv[]);

int RunReadCheck(void);

int RunLfbFormatCheck(void);

int RunSwapCheck(void);

int RunConsoleCheck(void);

int RunProfileCheck(void);

int RunScissorCheck(void);

int RunWindowOpenCheck(void);

int RunWindowTitleCheck(void);

int RunDecodeBenchmark(void);

int RunDecodeLayoutCheck(void);

int RunClearClipCheck(void);

int RunThumbnailChainCheck(void);

int RunChainRecycleCheck(void);

int RunDefaultsCheck(void);

int RunScanOutCheck(void);

int RunScanOutAspectCheck(void);

int RunModeSwitchCheck(void);

int RunWindowStretchCheck(void);

int RunAltEnterCheck(void);

int RunPreModeCheck(void);

int RunCursorCheck(void);
