#pragma once

#include <stdint.h>
#include <Windows.h>

#define CONSOLE_API

#ifdef __cplusplus

class ConsoleScreen
{
public:
	// 0x25
	// 0x0F
	ConsoleScreen();

	void SetSize(int columns, int rows);
	int GetColumns() const;
	int GetRows() const;

	void SetAttribute(uint8_t attribute);
	uint8_t GetAttribute() const;

	void SetCursorPosition(int column, int row);
	void SetCursorPositionClamped(int column, int row);
	void GetCursorPosition(int* column, int* row);

	void Clear(uint8_t attribute);

	void Fill(char character, uint8_t attribute, int count, int column, int row);

	void SetCell(int column, int row, char character, uint8_t attribute);
	void GetCell(int column, int row, char* character, uint8_t* attribute);

	void WriteCharacter(char character);

	void WriteText(const char* text);

	static ConsoleScreen& Default();

private:
	void Open();

	HANDLE handle;

	int columns;
	int rows;
	uint8_t attribute;
};

extern "C" {
#endif


CONSOLE_API void Console_SetSize(int columns, int rows);
CONSOLE_API int Console_GetColumns(void);
CONSOLE_API int Console_GetRows(void);
CONSOLE_API void Console_SetAttribute(uint8_t attribute);
CONSOLE_API uint8_t Console_GetAttribute(void);
CONSOLE_API void Console_SetCursorPosition(int column, int row);
CONSOLE_API void Console_SetCursorPositionClamped(int column, int row);
CONSOLE_API void Console_GetCursorPosition(int* column, int* row);
CONSOLE_API void Console_Clear(uint8_t attribute);
CONSOLE_API void Console_Fill(char character, uint8_t attribute, int count, int column, int row);
CONSOLE_API void Console_SetCell(int column, int row, char character, uint8_t attribute);
CONSOLE_API void Console_GetCell(int column, int row, char* character, uint8_t* attribute);
CONSOLE_API void Console_WriteCharacter(char character);
CONSOLE_API void Console_WriteText(const char* text);

#ifdef __cplusplus
}
#endif
