#pragma once

#if defined(__APPLE__)
#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION
#endif
#if defined(FUR_AWAY_USE_FREEGLUT)
#include <GL/freeglut.h>
#include <OpenGL/glu.h>
#define PAW_HAS_FREEGLUT 1
#else
#include <GLUT/glut.h>
#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#define PAW_HAS_FREEGLUT 0
#endif
#else
#include <GL/freeglut.h>
#include <GL/glu.h>
#define PAW_HAS_FREEGLUT 1
#endif
