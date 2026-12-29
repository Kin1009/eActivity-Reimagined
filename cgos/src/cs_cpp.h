/* Written by tools/cpp_pages.py: change notes/cpp/ and run it. */
#pragma once
#include "cs.h"

#define CPP_CHAPTERS 13
#define CPP_PAGES 105
#define TEXT_MAX 324
extern cs_topic_t const cs_cpp0, cs_cpp1, cs_cpp2, cs_cpp3, cs_cpp4, cs_cpp5, cs_cpp6, cs_cpp7, cs_cpp8, cs_cpp9, cs_cpp10, cs_cpp11, cs_cpp12;
#define CPP_TOPICS &cs_cpp0, &cs_cpp1, &cs_cpp2, &cs_cpp3, &cs_cpp4, &cs_cpp5, &cs_cpp6, &cs_cpp7, &cs_cpp8, &cs_cpp9, &cs_cpp10, &cs_cpp11, &cs_cpp12
#define CPP_KEPT(i) (i) == 0 ? PART_KEPT(cs_cpp0) : (i) == 1 ? PART_KEPT(cs_cpp1) : (i) == 2 ? PART_KEPT(cs_cpp2) : (i) == 3 ? PART_KEPT(cs_cpp3) : (i) == 4 ? PART_KEPT(cs_cpp4) : (i) == 5 ? PART_KEPT(cs_cpp5) : (i) == 6 ? PART_KEPT(cs_cpp6) : (i) == 7 ? PART_KEPT(cs_cpp7) : (i) == 8 ? PART_KEPT(cs_cpp8) : (i) == 9 ? PART_KEPT(cs_cpp9) : (i) == 10 ? PART_KEPT(cs_cpp10) : (i) == 11 ? PART_KEPT(cs_cpp11) : PART_KEPT(cs_cpp12)
