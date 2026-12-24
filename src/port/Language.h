#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Same order as in the European game
typedef enum { LANGUAGE_ENGLISH, LANGUAGE_FRENCH, LANGUAGE_GERMAN } Language;

// Reads the environment: SF64_LANGUAGE (en, fr, de) and SF64_VOICES (english, lylat).
// Only data from a European ROM contains the other languages.
void Language_Init(void);
Language Language_Get(void);

// The game data comes from a European ROM
int Language_IsEuropean(void);

// Translated pictures have other sizes. Sets the size of the picture and keeps its centre where it was.
void Language_FitTexture(const void* texture, unsigned int* width, unsigned int* height, float* xPos, float* yPos,
                         float xScale, float yScale);

#ifdef __cplusplus
}
#endif
