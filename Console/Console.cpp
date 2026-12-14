#include "pch.h"
#include "framework.h"
#include "ConsoleEmulation.h"

ConsoleScreen::ConsoleScreen()
{
	handle = INVALID_HANDLE_VALUE;
	columns = 80;
	rows = 25;
	attribute = 0x0F;
}

void ConsoleScreen::Open()
{
	if (handle == INVALID_HANDLE_VALUE)
	{
		handle = GetStdHandle(STD_OUTPUT_HANDLE);
	}
}

void ConsoleScreen::SetSize(int columns, int rows)
{
	this->columns = columns;
	this->rows = rows;
}

int ConsoleScreen::GetColumns() const
{
	return columns;
}

int ConsoleScreen::GetRows() const
{
	return rows;
}

void ConsoleScreen::SetAttribute(uint8_t attribute)
{
	this->attribute = attribute;
}

uint8_t ConsoleScreen::GetAttribute() const
{
	return attribute;
}

void ConsoleScreen::SetCursorPosition(int column, int row)
{
	Open();

	if (handle == INVALID_HANDLE_VALUE)
	{
		return;
	}

	if (column < 0 || column >= columns || row < 0 || row >= rows)
	{
		return;
	}

	COORD position;
	position.X = static_cast<SHORT>(column);
	position.Y = static_cast<SHORT>(row);
	SetConsoleCursorPosition(handle, position);
}

void ConsoleScreen::SetCursorPositionClamped(int column, int row)
{
	if (column < 0)
	{
		column = 0;
	}
	else if (column >= columns)
	{
		column = columns - 1;
	}

	if (row < 0)
	{
		row = 0;
	}
	else if (row >= rows)
	{
		row = rows - 1;
	}

	SetCursorPosition(column, row);
}

void ConsoleScreen::GetCursorPosition(int* column, int* row)
{
	Open();

	CONSOLE_SCREEN_BUFFER_INFO bufferInfo;
	if (handle == INVALID_HANDLE_VALUE || GetConsoleScreenBufferInfo(handle, &bufferInfo) == 0)
	{
		*column = 0;
		*row = 0;
		return;
	}

	*column = bufferInfo.dwCursorPosition.X;
	*row = bufferInfo.dwCursorPosition.Y;
}

void ConsoleScreen::Clear(uint8_t attribute)
{
	Fill(' ', attribute, columns * rows, 0, 0);
}

void ConsoleScreen::Fill(char character, uint8_t attribute, int count, int column, int row)
{
	Open();

	if (handle == INVALID_HANDLE_VALUE || count <= 0)
	{
		return;
	}

	WORD wordAttribute = (WORD)attribute;

	while (count > 0 && row < rows)
	{
		if (column >= columns)
		{
			column = 0;
			row++;
			continue;
		}

		int runLength = columns - column;
		if (runLength > count)
		{
			runLength = count;
		}

		COORD origin;
		origin.X = static_cast<SHORT>(column);
		origin.Y = static_cast<SHORT>(row);

		DWORD iWritten;
		FillConsoleOutputCharacterA(handle, character, static_cast<DWORD>(runLength), origin, &iWritten);
		FillConsoleOutputAttribute(handle, wordAttribute, static_cast<DWORD>(runLength), origin, &iWritten);

		count -= runLength;
		column = 0;
		row++;
	}
}

void ConsoleScreen::SetCell(int column, int row, char character, uint8_t attribute)
{
	Open();

	if (handle == INVALID_HANDLE_VALUE || column < 0 || column >= columns || row < 0 || row >= rows)
	{
		return;
	}

	COORD position;
	position.X = static_cast<SHORT>(column);
	position.Y = static_cast<SHORT>(row);

	DWORD iWritten;
	WriteConsoleOutputCharacterA(handle, &character, 1, position, &iWritten);

	WORD wordAttribute = (WORD)attribute;
	WriteConsoleOutputAttribute(handle, &wordAttribute, 1, position, &iWritten);
}

void ConsoleScreen::GetCell(int column, int row, char* character, uint8_t* attribute)
{
	Open();

	if (handle == INVALID_HANDLE_VALUE || column < 0 || column >= columns || row < 0 || row >= rows)
	{
		*character = ' ';
		*attribute = 0;
		return;
	}

	COORD position;
	position.X = static_cast<SHORT>(column);
	position.Y = static_cast<SHORT>(row);

	DWORD iRead;
	ReadConsoleOutputCharacterA(handle, character, 1, position, &iRead);

	WORD wordAttribute = 0;
	ReadConsoleOutputAttribute(handle, &wordAttribute, 1, position, &iRead);
	*attribute = static_cast<uint8_t>(wordAttribute);
}

void ConsoleScreen::WriteCharacter(char character)
{
	Open();

	if (handle == INVALID_HANDLE_VALUE)
	{
		return;
	}

	CONSOLE_SCREEN_BUFFER_INFO bufferInfo;
	if (GetConsoleScreenBufferInfo(handle, &bufferInfo) == 0)
	{
		return;
	}

	int column = bufferInfo.dwCursorPosition.X;
	int row = bufferInfo.dwCursorPosition.Y;

	if (column < 0 || column >= columns || row < 0 || row >= rows)
	{
		return;
	}

	SetCell(column, row, character, attribute);

	int index = row * columns + column + 1;
	if (index >= columns * rows)
	{
		index = columns * rows - 1;
	}

	SetCursorPosition(index % columns, index / columns);
}

void ConsoleScreen::WriteText(const char* text)
{
	while (*text != '\0')
	{
		WriteCharacter(*text);
		text++;
	}
}

ConsoleScreen& ConsoleScreen::Default()
{
	static ConsoleScreen defaultScreen;
	return defaultScreen;
}

void Console_SetSize(int columns, int rows)
{
	ConsoleScreen::Default().SetSize(columns, rows);
}

int Console_GetColumns()
{
	return ConsoleScreen::Default().GetColumns();
}

int Console_GetRows()
{
	return ConsoleScreen::Default().GetRows();
}

void Console_SetAttribute(uint8_t attribute)
{
	ConsoleScreen::Default().SetAttribute(attribute);
}

uint8_t Console_GetAttribute()
{
	return ConsoleScreen::Default().GetAttribute();
}

void Console_SetCursorPosition(int column, int row)
{
	ConsoleScreen::Default().SetCursorPosition(column, row);
}

void Console_SetCursorPositionClamped(int column, int row)
{
	ConsoleScreen::Default().SetCursorPositionClamped(column, row);
}

void Console_GetCursorPosition(int* column, int* row)
{
	ConsoleScreen::Default().GetCursorPosition(column, row);
}

void Console_Clear(uint8_t attribute)
{
	ConsoleScreen::Default().Clear(attribute);
}

void Console_Fill(char character, uint8_t attribute, int count, int column, int row)
{
	ConsoleScreen::Default().Fill(character, attribute, count, column, row);
}

void Console_SetCell(int column, int row, char character, uint8_t attribute)
{
	ConsoleScreen::Default().SetCell(column, row, character, attribute);
}

void Console_GetCell(int column, int row, char* character, uint8_t* attribute)
{
	ConsoleScreen::Default().GetCell(column, row, character, attribute);
}

void Console_WriteCharacter(char character)
{
	ConsoleScreen::Default().WriteCharacter(character);
}

void Console_WriteText(const char* text)
{
	ConsoleScreen::Default().WriteText(text);
}
