#pragma once
/* Shell -> kernel: time in local minutes (-1 if unknown), sound level and cap.
 * Reply: poll quickly while visible, plus optional absolute volume and commit. */
enum { ACTIVE=64, SAVE=128, LEVEL=63 };
int shadeExchange(int minutes,int volume,int cap);
int shadeFront(int count,int id,int x,int y);
