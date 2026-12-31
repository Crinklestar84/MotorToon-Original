#include <windows.h>
#include <stdio.h>
#include "psx.h"
static LONG CALLBACK h(EXCEPTION_POINTERS *e){ if(e->ExceptionRecord->ExceptionCode<0xc0000000) return 0; char *b=(char*)GetModuleHandle(0);
 fprintf(stderr,"EXC %lx at +%llx addr %llx frame %u pc %x ra %x sp %x\n",e->ExceptionRecord->ExceptionCode,(unsigned long long)((char*)e->ExceptionRecord->ExceptionAddress-b),(unsigned long long)e->ExceptionRecord->ExceptionInformation[1],frame_count,cpu.pc,R(31),R(29));
 unsigned long long *s=(void*)e->ContextRecord->Rsp; int n=0; for(int i=0;i<4000&&n<24;i++){ unsigned long long v; SIZE_T g; if(!ReadProcessMemory(GetCurrentProcess(),s+i,&v,8,&g))break; if(v>(unsigned long long)b+0x1000&&v<(unsigned long long)b+0x280000){fprintf(stderr," %llx",v-(unsigned long long)b+0x140000000ull);n++;} } fprintf(stderr,"\n"); for(int i=0;i<32;i++) fprintf(stderr,"r%d=%x%c",i,R(i),i%8==7?10:32); for(int i=0;i<128;i++) fprintf(stderr,"%08x%c",*(u32*)(scratch+i*4),i%8==7?10:32); fflush(stderr); ExitProcess(9);}
__attribute__((constructor)) static void i(void){ AddVectoredExceptionHandler(1,h); ULONG z=65536; SetThreadStackGuarantee(&z);}
