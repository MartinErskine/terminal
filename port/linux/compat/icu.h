#pragma once
#include <unicode/utext.h>
#include <unicode/uregex.h>
#include <unicode/uldnames.h>
#include <unicode/uidna.h>
#include <unicode/ubrk.h>
#ifndef IS_HIGH_SURROGATE
#define IS_HIGH_SURROGATE(c) ((c) >= 0xD800 && (c) <= 0xDBFF)
#endif
