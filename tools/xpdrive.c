/* Drives a calc.exe (Windows XP) window: presses buttons from a list and writes down the display.
 *   xpdrive.exe calc.exe sessions.txt result.txt
 * Build: i686-w64-mingw32-gcc -O2 -municode -DUNICODE -D_UNICODE -static -o xpdrive.exe xpdrive.c -lversion
 * It sends messages only to the calc.exe process it has started itself. No network, no registry. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const char *name; const char *chars; int ctrl; int vk[3]; const WCHAR *text[3]; } KEY;
/* name, plain characters, Ctrl+letter, virtual keys (0x100 = with Shift), button text as a fallback.
 * The shortcuts are the ones documented in the help of the XP calculator. */
static const KEY keys[] = {
 {"0","0",0,{'0',0x60},{L"0"}},{"1","1",0,{'1',0x61},{L"1"}},{"2","2",0,{'2',0x62},{L"2"}},{"3","3",0,{'3',0x63},{L"3"}},
 {"4","4",0,{'4',0x64},{L"4"}},{"5","5",0,{'5',0x65},{L"5"}},{"6","6",0,{'6',0x66},{L"6"}},{"7","7",0,{'7',0x67},{L"7"}},
 {"8","8",0,{'8',0x68},{L"8"}},{"9","9",0,{'9',0x69},{L"9"}},
 {"A","Aa",0,{'A',0x141},{L"A"}},{"B","Bb",0,{'B',0x142},{L"B"}},{"C","Cc",0,{'C',0x143},{0}},{"D","Dd",0,{'D',0x144},{L"D"}},
 {"E","Ee",0,{'E',0x145},{L"E"}},{"F","Ff",0,{'F',0x146},{L"F"}},
 {".",".,",0,{0x6E,0xBE,0xBC},{L".",L","}},{"+","+",0,{0x6B,0x1BB},{L"+"}},{"-","-",0,{0x6D,0xBD},{L"-"}},
 {"*","*",0,{0x6A,0x138},{L"*"}},{"/","/",0,{0x6F,0xBF},{L"/"}},{"=","=",0,{0x0D,0xBB},{L"="}},
 {"%","%",0,{0x135},{L"%"}},{"sqrt","@",0,{0x132},{L"sqrt",L"sqt"}},{"1/x","Rr",0,{'R'},{L"1/x"}},
 {"neg","",0,{0x78},{L"+/-"}},{"back","",0,{0x08},{L"Back",L"Backspace"}},
 {"ce","",0,{0x2E},{L"CE"}},{"c","\x1b",0,{0x1B},{0}},
 {"mc","",'L',{0},{L"MC"}},{"mr","",'R',{0},{L"MR"}},{"ms","",'M',{0},{L"MS"}},{"m+","",'P',{0},{L"M+"}},
 {"(","(",0,{0x139},{L"("}},{")",")",0,{0x130},{L")"}},
 {"mod","%",0,{0x135},{L"Mod"}},{"and","&",0,{0x137},{L"And"}},{"or","|",0,{0x1DC},{L"Or"}},{"xor","^",0,{0x136},{L"Xor"}},
 {"lsh","<",0,{0x1BC},{L"Lsh"}},{"not","~",0,{0x1C0},{L"Not"}},{"int",";",0,{0xBA},{L"Int"}},
 {"x^y","Yy",0,{'Y'},{L"x^y"}},{"x^2","@",0,{0x132},{L"x^2"}},{"x^3","#",0,{0x133},{L"x^3"}},{"n!","!",0,{0x131},{L"n!"}},
 {"sin","Ss",0,{'S'},{L"sin"}},{"cos","Oo",0,{'O'},{L"cos"}},{"tan","Tt",0,{'T'},{L"tan"}},
 {"ln","Nn",0,{'N'},{L"ln"}},{"log","Ll",0,{'L'},{L"log"}},{"exp","Xx",0,{'X'},{L"Exp"}},{"pi","Pp",0,{'P'},{L"pi",L"PI"}},
 {"inv","Ii",0,{'I'},{L"Inv"}},{"hyp","Hh",0,{'H'},{L"Hyp"}},
 {"hex","",0,{0x74},{L"Hex"}},{"dec","",0,{0x75},{L"Dec"}},{"oct","",0,{0x76},{L"Oct"}},{"bin","",0,{0x77},{L"Bin"}},
 {"deg","",0,{0x71},{L"Degrees"}},{"rad","",0,{0x72},{L"Radians"}},{"grad","",0,{0x73},{L"Grads"}},
};
#define NK ((int)(sizeof(keys)/sizeof(*keys)))
static int ids[2][NK];                 /* command numbers: [0] standard, [1] scientific */
#pragma pack(push,1)
typedef struct { WORD flags, ansi, id, pad; } ACC;
#pragma pack(pop)
static struct { int n; ACC a[256]; WCHAR name[32]; } tab[8]; static int ntab;
static FILE *out; static HWND top, disp; static DWORD pid; static HANDLE proc; static int mode = -1;
static WCHAR exe[MAX_PATH];

static void put(const WCHAR *w) { char b[2048]; WideCharToMultiByte(CP_UTF8,0,w,-1,b,sizeof b,0,0); fputs(b,out); }
static int text(HWND h, WCHAR *b, int n) { DWORD_PTR r; b[0]=0; return !!SendMessageTimeoutW(h,WM_GETTEXT,n,(LPARAM)b,SMTO_ABORTIFHUNG,8000,&r); }

static BOOL CALLBACK onTable(HMODULE m, LPCWSTR t, LPWSTR name, LONG_PTR p)
{
    HRSRC r = FindResourceW(m,name,t); if (!r || ntab==8) return TRUE;
    const ACC *a = LockResource(LoadResource(m,r)); int n = SizeofResource(m,r)/8;
    if (n>256) n=256;
    memcpy(tab[ntab].a,a,n*8); tab[ntab].n=n;
    if (IS_INTRESOURCE(name)) wsprintfW(tab[ntab].name,L"#%d",(int)(ULONG_PTR)name); else lstrcpynW(tab[ntab].name,name,32);
    ntab++; return TRUE;
}
static int modeId[2];                  /* View menu: first item Standard, second Scientific */
static BOOL CALLBACK onMenu(HMODULE m, LPCWSTR t, LPWSTR name, LONG_PTR p)
{
    HMENU h=LoadMenuW(m,name), v=h?GetSubMenu(h,1):0;
    if (v && !modeId[0]) { int a=GetMenuItemID(v,0), b=GetMenuItemID(v,1); if (a>0 && b>0) { modeId[0]=a; modeId[1]=b; } }
    if (h) DestroyMenu(h);
    return TRUE;
}
static int inTable(int t, const KEY *k)
{
    for (int i=0;i<tab[t].n;i++) {
        const ACC *a=&tab[t].a[i]; int f=a->flags; if (f&FALT) continue;
        if (f&FVIRTKEY) {
            if (k->ctrl) { if ((f&FCONTROL) && a->ansi==k->ctrl) return a->id; continue; }
            if (f&FCONTROL) continue;
            for (int j=0;j<3;j++) if (k->vk[j] && (k->vk[j]&0xFF)==a->ansi && !!(k->vk[j]&0x100)==!!(f&FSHIFT)) return a->id;
        } else {
            if (k->ctrl) { if (a->ansi==k->ctrl-64) return a->id; continue; }
            if (a->ansi && a->ansi<128 && strchr(k->chars,a->ansi)) return a->id;
        }
    }
    return 0;
}
typedef struct { const WCHAR *want; int id; } FIND;
static BOOL CALLBACK onText(HWND h, LPARAM p)
{
    FIND *f=(FIND*)p; WCHAR c[64],b[256]; if (!IsWindowVisible(h)) return TRUE;
    GetClassNameW(h,c,64); if (lstrcmpiW(c,L"Button")) return TRUE;
    text(h,b,256); if (!lstrcmpiW(b,f->want)) { f->id=GetDlgCtrlID(h); return FALSE; }
    return TRUE;
}
static int cIds[8], nc;                /* two buttons are called "C": clear and the hexadecimal digit */
static BOOL CALLBACK onC(HWND h, LPARAM p)
{
    WCHAR c[64],b[64]; GetClassNameW(h,c,64); if (lstrcmpiW(c,L"Button")||!IsWindowVisible(h)) return TRUE;
    text(h,b,64); if (!lstrcmpW(b,L"C") && nc<8) cIds[nc++]=GetDlgCtrlID(h);
    return TRUE;
}
static int keyNo(const char *s) { for (int i=0;i<NK;i++) if (!strcmp(keys[i].name,s)) return i; return -1; }
static void resolve(int m)
{
    static const KEY s={"","Ss",0,{'S'},{0}}, *sp=&s; int t=-1;
    for (int i=0;i<ntab;i++) if (!!inTable(i,sp)==m) { t=i; break; }
    if (t<0 && ntab==1) t=0;
    fprintf(out,"# keys %s:",m?"scientific":"standard");
    for (int i=0;i<NK;i++) {
        const char *how="table"; ids[m][i] = t>=0 ? inTable(t,&keys[i]) : 0;
        if (ids[m][i] && tab[t].n && ntab==1 && strchr("%@",keys[i].chars[0]?keys[i].chars[0]:'x') && !GetDlgItem(top,ids[m][i])) ids[m][i]=0;
        if (!ids[m][i]) for (int j=0;j<3 && keys[i].text[j] && !ids[m][i];j++) { FIND f={keys[i].text[j],0}; EnumChildWindows(top,onText,(LPARAM)&f); ids[m][i]=f.id; how="text"; }
        fprintf(out," %s=%d%s",keys[i].name,ids[m][i],ids[m][i]&&*how=='t'&&how[1]=='e'?"t":"");
    }
    int *c=&ids[m][keyNo("c")], *hx=&ids[m][keyNo("C")], ce=ids[m][keyNo("ce")];
    nc=0; EnumChildWindows(top,onC,0);
    for (int i=0;i<nc && !*c;i++) if (abs(cIds[i]-ce)<=2) *c=cIds[i];
    for (int i=0;i<nc && !*hx && m;i++) if (cIds[i]!=*c) *hx=cIds[i];
    fprintf(out," | c=%d C=%d\n",*c,*hx);
}
static BOOL CALLBACK onTop(HWND h, LPARAM p)
{
    DWORD q; GetWindowThreadProcessId(h,&q);
    if (q==pid && IsWindowVisible(h) && GetMenu(h) && GetWindow(h,GW_CHILD)) { *(HWND*)p=h; return FALSE; }
    return TRUE;
}
static int number(const WCHAR *b)
{
    int d=0; while (*b==' '||*b=='-') b++;
    for (;*b;b++) { if (*b>='0'&&*b<='9') d++; else if (*b!='.'&&*b!=','&&*b!=' ') return 0; }
    return d;
}
static BOOL CALLBACK onDisp(HWND h, LPARAM p)
{
    WCHAR c[64],b[512]; GetClassNameW(h,c,64); if (!lstrcmpiW(c,L"Button")||!IsWindowVisible(h)) return TRUE;
    text(h,b,512); if (number(b)) { *(HWND*)p=h; return FALSE; }
    return TRUE;
}
static int nvis; static BOOL CALLBACK onCount(HWND h, LPARAM p) { nvis+=!!IsWindowVisible(h); return TRUE; }
static BOOL CALLBACK onDump(HWND h, LPARAM p)
{
    WCHAR c[64],b[256]; GetClassNameW(h,c,64); text(h,b,256);
    for (WCHAR *s=b;*s;s++) if (*s<32) *s=' ';
    fprintf(out,"# control id=%d vis=%d class=",GetDlgCtrlID(h),IsWindowVisible(h)); put(c); fputs(" text=",out); put(b); fputc('\n',out); return TRUE;
}
static int press(int id)
{
    DWORD_PTR r; HWND c=GetDlgItem(top,id);
    return !!SendMessageTimeoutW(top,WM_COMMAND,id,(LPARAM)c,SMTO_ABORTIFHUNG,8000,&r);
}
static int findTop(void)
{
    for (int i=0;i<300;i++) { top=disp=0; EnumWindows(onTop,(LPARAM)&top); if (top) { EnumChildWindows(top,onDisp,(LPARAM)&disp); if (disp) return 1; } Sleep(100); }
    return 0;
}
static void stop(void) { if (proc) { TerminateProcess(proc,0); WaitForSingleObject(proc,5000); CloseHandle(proc); proc=0; } mode=-1; }
static int start(void)
{
    STARTUPINFOW si={sizeof si}; PROCESS_INFORMATION pi; WCHAR cmd[MAX_PATH+3]; wsprintfW(cmd,L"\"%s\"",exe);
    if (!CreateProcessW(exe,cmd,0,0,0,0,0,0,&si,&pi)) { fprintf(stderr,"cannot start calc.exe, error %lu\n",GetLastError()); return 0; }
    proc=pi.hProcess; pid=pi.dwProcessId; CloseHandle(pi.hThread); WaitForInputIdle(proc,10000);
    if (!findTop()) { fprintf(stderr,"calculator window or its display not found\n"); return 0; }
    return 1;
}
static int byName(const char *s);
static int setMode(int m)
{
    if (mode==m) return 1;
    if (!modeId[m]) return 0;
    if (mode>=0) byName("c");                   /* the display is found by its number, not by "Cannot divide by zero" */
    press(modeId[m]);
    Sleep(150); if (!findTop()) return 0;
    mode=m; return 1;
}
/* Inv and Hyp are check boxes: they need a real click, otherwise the mark does not change */
static int byName(const char *s)
{
    int k=keyNo(s); DWORD_PTR r; HWND h; if (k<0||!ids[mode][k]) return -1;
    if ((!strcmp(s,"inv")||!strcmp(s,"hyp")) && (h=GetDlgItem(top,ids[mode][k]))) return !!SendMessageTimeoutW(h,BM_CLICK,0,0,SMTO_ABORTIFHUNG,8000,&r);
    return press(ids[mode][k]);
}
/* A radio button of XP does not always react to the first message: repeat until it is marked */
static void radio(const char *s)
{
    DWORD_PTR r=0; HWND h=GetDlgItem(top,ids[mode][keyNo(s)]);
    for (int i=0;i<20;i++) {
        byName(s);
        if (!h || (SendMessageTimeoutW(h,BM_GETCHECK,0,0,SMTO_ABORTIFHUNG,8000,&r) && r==BST_CHECKED)) break;
        SendMessageTimeoutW(h,BM_CLICK,0,0,SMTO_ABORTIFHUNG,8000,&r); Sleep(20);
    }
}
static void uncheck(const char *s)
{
    DWORD_PTR r=0; HWND h=GetDlgItem(top,ids[mode][keyNo(s)]);
    if (h && SendMessageTimeoutW(h,BM_GETCHECK,0,0,SMTO_ABORTIFHUNG,8000,&r) && r==BST_CHECKED) byName(s);
}

static void describe(void)
{
    DWORD z,n=GetFileVersionInfoSizeW(exe,&z); void *b=n?malloc(n):0; VS_FIXEDFILEINFO *f; UINT l;
    if (b && GetFileVersionInfoW(exe,0,n,b) && VerQueryValueW(b,L"\\",(void**)&f,&l))
        fprintf(out,"# calc.exe version %d.%d.%d.%d\n",HIWORD(f->dwFileVersionMS),LOWORD(f->dwFileVersionMS),HIWORD(f->dwFileVersionLS),LOWORD(f->dwFileVersionLS));
    free(b);
    HMODULE m=LoadLibraryExW(exe,0,LOAD_LIBRARY_AS_DATAFILE);
    if (m) { EnumResourceNamesW(m,(LPCWSTR)RT_ACCELERATOR,onTable,0); EnumResourceNamesW(m,(LPCWSTR)RT_MENU,onMenu,0); FreeLibrary(m); }
    fprintf(out,"# menu %d %d\n",modeId[0],modeId[1]);
    for (int t=0;t<ntab;t++) { fputs("# shortcuts ",out); put(tab[t].name); for (int i=0;i<tab[t].n;i++) fprintf(out," %x:%x=%d",tab[t].a[i].flags&0x7F,tab[t].a[i].ansi,tab[t].a[i].id); fputc('\n',out); }
}
/* Make sure the calculator really counts in degrees: sin 90 must be 1 */
static int retries, failed;
static void angle(void)
{
    WCHAR b[256]; DWORD_PTR r; HWND h=GetDlgItem(top,ids[1][keyNo("deg")]), g=GetDlgItem(top,ids[1][keyNo("rad")]);
    for (int i=0;i<20;i++) {
        byName("c"); byName("9"); byName("0"); byName("sin"); text(disp,b,256); byName("c");
        if (b[0]=='1' && (b[1]=='.'||b[1]==','||!b[1]) && (b[1]==0||b[2]==0||b[2]==' ')) return;
        retries++;
        if (i&1) { if (g) SendMessageTimeoutW(g,BM_CLICK,0,0,SMTO_ABORTIFHUNG,8000,&r); if (h) SendMessageTimeoutW(h,BM_CLICK,0,0,SMTO_ABORTIFHUNG,8000,&r); }
        else byName("deg");
        Sleep(20);
    }
    failed++;
}
int wmain(int argc, WCHAR **argv)
{
    static char line[8192]; static WCHAR b[1024]; int n=0, lost=0;
    if (argc<4) { fprintf(stderr,"xpdrive calc.exe sessions.txt result.txt\n"); return 2; }
    GetFullPathNameW(argv[1],MAX_PATH,exe,0);
    FILE *in=_wfopen(argv[2],L"rb"); out=_wfopen(argv[3],L"wb"); if (!in||!out) { fprintf(stderr,"cannot open files\n"); return 2; }
    describe(); fflush(out);
    if (!start()) { stop(); fputs("# FAILED: no window\n",out); fclose(out); return 1; }
    for (int m=0;m<2;m++) {
        if (!setMode(m)) { fprintf(out,"# FAILED: cannot switch to mode %d\n",m); fclose(out); stop(); return 1; }
        nvis=0; EnumChildWindows(top,onCount,0); fprintf(out,"# mode %d, visible controls %d\n",m,nvis);
        EnumChildWindows(top,onDump,0); resolve(m);
    }
    while (fgets(line,sizeof line,in)) {
        line[strcspn(line,"\r\n")]=0; if (!*line||*line=='#') continue;
        if (n && n%200==0) { stop(); fprintf(stderr,"\r%d",n); }
        if (!proc && !start()) { fputs("# FAILED: restart\n",out); break; }
        if (!setMode(line[0]-'0') && (stop(), !start() || !setMode(line[0]-'0'))) { fputs("# FAILED: mode\n",out); break; }
        fprintf(out,"%s\n",line); n++;
        if (mode) { radio("dec"); radio("deg"); uncheck("inv"); uncheck("hyp"); if (strstr(line,"sin")||strstr(line,"cos")||strstr(line,"tan")) angle(); }
        byName("c"); byName("mc"); byName("c");         /* after an error MC does nothing */
        for (char *t=strtok(line+2," ");t;t=strtok(0," ")) {
            int r=byName(t);
            if (r<0) { fputs("NOKEY\t",out); lost++; break; }
            if (!r || !text(disp,b,1024)) { fputs("HANG\t",out); stop(); break; }
            put(b); fputc('\t',out);
        }
        fputc('\n',out);
    }
    stop(); fprintf(out,"# done %d, unknown keys %d, angle retries %d, failed %d\n",n,lost,retries,failed); fclose(out); fprintf(stderr,"\r%d sessions done\n",n); return 0;
}
