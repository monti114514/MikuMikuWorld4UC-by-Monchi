#pragma once
#include <cstdio>

#ifdef _DEBUG
#define PRINT_DEBUG(...)                                                                           \
	do                                                                                             \
	{                                                                                              \
		fprintf(stderr, __VA_ARGS__);                                                              \
		fprintf(stderr, "\n");                                                                     \
	} while (0)
#else
#define PRINT_DEBUG(...)                                                                           \
	do                                                                                             \
	{                                                                                              \
	} while (0)
#endif // _DEBUG
