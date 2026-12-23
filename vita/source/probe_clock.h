#pragma once
extern "C" unsigned sceKernelGetProcessTimeLow(void);
inline unsigned probe_now() { return sceKernelGetProcessTimeLow(); }
