// Resonanz Master - standalone C++17 mastering application with native Windows GUI.
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <sstream>
#include "dsp.hpp"
#include "presets.hpp"

namespace fs = std::filesystem;

// The mastering chain below is intentionally unchanged from the original project.
static void master(Audio& a, const Preset& p) {
    double sr = a.sampleRate;
    std::cout << "  Loudness original: " << measureLUFS(a) << " LUFS\n";
    applyFilter(a, Biquad::make(Biquad::HighPass, sr, 25, 0));
    double pre = dbToLin(-18 - measureLUFS(a));
    for (auto& c : a.ch) for (auto& s : c) s = (float)(s * pre);
    applyFilter(a, Biquad::make(Biquad::LowShelf, sr, 100, p.lowShelf));
    applyFilter(a, Biquad::make(Biquad::Peak, sr, 400, p.lowMidPeak, 0.9));
    applyFilter(a, Biquad::make(Biquad::Peak, sr, 3000, p.presence, 0.8));
    applyFilter(a, Biquad::make(Biquad::HighShelf, sr, 12000, p.air));
    // Correcao tonal especifica dos dois presets, antes da dinamica.
    if (p.name == "Fire") {
        // Corpo nos graves medios e leve densidade harmonica para um resultado mais quente.
        applyFilter(a, Biquad::make(Biquad::Peak, sr, 185, 1.1, 0.85));
        applyFilter(a, Biquad::make(Biquad::Peak, sr, 520, 0.45, 1.0));
    }
    if (p.expand > 0) upwardExpand(a, p.expand);
    compress(a, p.compThresh, p.compRatio, p.compAtt, p.compRel);
    if (p.name == "Tape") {
        // Inspiracao no bus compressor VCA de consoles SSL: ataque moderado,
        // release musical e compressao de cola, sem copiar um circuito especifico.
        compress(a, -16.5, 2.0, 10.0, 120.0, 4.0, 0.0);
        // Segundo estagio sutil de saturacao assimetrica para textura de fita/console.
        saturate(a, 1.65, 0.12, 0.035);
        applyFilter(a, Biquad::make(Biquad::Peak, sr, 220, 0.35, 0.8));
    }
    if (p.name == "Fire") {
        // Saturacao suave adiciona calor sem transformar o preset em distorcao.
        saturate(a, 1.55, 0.10, 0.025);
    }
    if (p.satMix > 0) saturate(a, p.satDrive, p.satMix, p.satAsym);
    if (p.reverbMix > 0) reverb(a, p.reverbMix);
    stereoWidth(a, p.width);
    for (int it = 0; it < 3; ++it) {
        double g = dbToLin(p.targetLUFS - measureLUFS(a));
        for (auto& c : a.ch) for (auto& s : c) s = (float)(s * g);
        limit(a, -1.0);
    }
    std::cout << "  Loudness final:    " << measureLUFS(a) << " LUFS (teto -1 dBFS)\n";
}

namespace {
constexpr UINT WM_MASTER_DONE = WM_APP + 7;
const COLORREF BG = RGB(13, 17, 25), PANEL = RGB(22, 28, 39), PANEL2 = RGB(29, 37, 50);
const COLORREF WHITE = RGB(237, 242, 248), MUTED = RGB(145, 158, 177), ACCENT = RGB(57, 214, 169);
HWND gWnd{}; HFONT fTitle{}, fBody{}, fSmall{}, fButton{};
std::wstring inputPath, outputPath, statusText = L"Pronto para masterizar";
int selectedPreset = 0; std::atomic_bool busy{false}; bool completed = false, failed = false;
std::mutex stateMutex;
RECT rInput{48,184,570,242}, rOutput{48,286,570,344}, rPreset{620,184,1030,242}, rProcess{620,430,1030,494};

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,w.data(),n);
    if (!w.empty() && w.back()==0) w.pop_back(); return w;
}
std::string narrow(const std::wstring& s) {
    if (s.empty()) return {};
    int n=WideCharToMultiByte(CP_ACP,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);
    std::string v(n,'\0'); WideCharToMultiByte(CP_ACP,0,s.c_str(),-1,v.data(),n,nullptr,nullptr);
    if (!v.empty() && v.back()==0) v.pop_back(); return v;
}
void setStatus(const std::wstring& s, bool done=false, bool error=false) {
    std::lock_guard<std::mutex> lock(stateMutex); statusText=s; completed=done; failed=error;
    if (gWnd) InvalidateRect(gWnd,nullptr,FALSE);
}
void fill(HDC dc, RECT r, COLORREF c, int radius=12) {
    HBRUSH b=CreateSolidBrush(c); HPEN p=CreatePen(PS_NULL,0,c); auto ob=SelectObject(dc,b); auto op=SelectObject(dc,p);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius); SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(b); DeleteObject(p);
}
void text(HDC dc, const std::wstring& s, int x,int y,HFONT font,COLORREF color) {
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color); auto old=SelectObject(dc,font);
    TextOutW(dc,x,y,s.c_str(),(int)s.size()); SelectObject(dc,old);
}
void centered(HDC dc,const std::wstring& s,RECT r,HFONT font,COLORREF color) {
    SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color); auto old=SelectObject(dc,font);
    DrawTextW(dc,s.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS); SelectObject(dc,old);
}
RECT presetTagRect(int index) {
    const int left = 624, top = 238, width = 92, height = 38, gap = 9;
    return RECT{left + index * (width + gap), top, left + index * (width + gap) + width, top + height};
}
void drawWave(HDC dc, RECT r) {
    HPEN p=CreatePen(PS_SOLID,1,RGB(39,91,91)); auto old=SelectObject(dc,p);
    int mid=(r.top+r.bottom)/2, w=r.right-r.left;
    for(int i=0;i<w;i+=7){ int amp=5+(int)(17.0*(0.5+0.5*std::sin(i*0.071))*((i%29)/29.0+0.25)); MoveToEx(dc,r.left+i,mid-amp,nullptr); LineTo(dc,r.left+i,mid+amp); }
    SelectObject(dc,old); DeleteObject(p);
}
void paint(HWND hwnd) {
    PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps); RECT client; GetClientRect(hwnd,&client);
    HBRUSH bg=CreateSolidBrush(BG); FillRect(dc,&client,bg); DeleteObject(bg);
    text(dc,L"RESONANZ",48,32,fTitle,WHITE); text(dc,L"MASTER",220,38,fBody,ACCENT);
    text(dc,L"AUDIO MASTERING SUITE",48,75,fSmall,MUTED);
    RECT badge{884,35,1030,67}; fill(dc,badge,RGB(24,54,51),16); centered(dc,L"STANDALONE  /  WAV",badge,fSmall,ACCENT);
    RECT hero{48,108,1030,158}; fill(dc,hero,PANEL,10);
    text(dc,L"Masterizacao com precisao. Som com identidade.",68,124,fBody,WHITE);
    // Input card
    RECT c1{32,166,590,266}; fill(dc,c1,PANEL); text(dc,L"01  /  ARQUIVO DE ENTRADA",52,174,fSmall,MUTED);
    text(dc,L"Arquivo WAV",52,204,fBody,WHITE); text(dc,L"Selecionar",480,210,fSmall,ACCENT);
    RECT line1{52,238,570,239}; fill(dc,line1,PANEL2,1);
    std::wstring shown=inputPath.empty()?L"Nenhum arquivo selecionado":fs::path(inputPath).filename().wstring();
    text(dc,shown,52,246,fSmall,inputPath.empty()?MUTED:WHITE);
    // Output card
    RECT c2{32,278,590,374}; fill(dc,c2,PANEL); text(dc,L"02  /  DESTINO",52,286,fSmall,MUTED);
    text(dc,L"Arquivo masterizado",52,316,fBody,WHITE); text(dc,L"Salvar como",462,322,fSmall,ACCENT);
    RECT line2{52,350,570,351}; fill(dc,line2,PANEL2,1);
    std::wstring outShown=outputPath.empty()?L"Mesmo diretorio do arquivo original":fs::path(outputPath).filename().wstring();
    text(dc,outShown,52,357,fSmall,outputPath.empty()?MUTED:WHITE);
    // Preset card
    RECT c3{604,166,1046,374}; fill(dc,c3,PANEL); text(dc,L"03  /  CHARACTER",624,174,fSmall,MUTED);
    text(dc,L"Preset de masterizacao",624,204,fBody,WHITE);
    // Presets em tags clicaveis, sempre visiveis (sem menu suspenso).
    for (int i = 0; i < (int)presets().size(); ++i) {
        RECT tag = presetTagRect(i);
        COLORREF tagBg = (i == selectedPreset) ? RGB(29, 76, 67) : PANEL2;
        COLORREF tagFg = (i == selectedPreset) ? ACCENT : WHITE;
        fill(dc, tag, tagBg, 10);
        centered(dc, widen(presets()[i].name), tag, fBody, tagFg);
    }
    text(dc,widen(presets()[selectedPreset].desc),624,292,fSmall,MUTED);
    // Fixed processing profile
    RECT stats{32,388,590,510}; fill(dc,stats,PANEL);
    text(dc,L"PROCESSING CHAIN",52,400,fSmall,MUTED);
    text(dc,L"EQ  /  COMPRESSOR  /  SATURATION",52,430,fBody,WHITE);
    text(dc,L"STEREO IMAGE  /  LUFS NORMALIZATION",52,458,fBody,WHITE);
    text(dc,L"TRUE PEAK LIMITER  -1 dBFS  /  24-BIT",52,486,fSmall,ACCENT);
    // Action card
    RECT action{604,388,1046,510}; fill(dc,action,PANEL);
    text(dc,L"READY WHEN YOU ARE",624,400,fSmall,MUTED);
    RECT btn=rProcess; fill(dc,btn,busy?RGB(47,76,75):ACCENT,12);
    centered(dc,busy?L"MASTERIZANDO...":L"INICIAR MASTERIZACAO   →",btn,fButton,RGB(10,25,27));
    // Status footer
    RECT footer{32,526,1046,574}; fill(dc,footer,RGB(18,24,34),9);
    COLORREF dot=failed?RGB(244,104,104):(completed?ACCENT:(busy?RGB(245,190,85):MUTED));
    HBRUSH db=CreateSolidBrush(dot); HBRUSH ob=(HBRUSH)SelectObject(dc,db); Ellipse(dc,53,545,63,555); SelectObject(dc,ob); DeleteObject(db);
    std::wstring st; {std::lock_guard<std::mutex> lock(stateMutex); st=statusText;}
    text(dc,st,76,541,fSmall,WHITE);
    text(dc,L"RESONANZ MASTER  •  C++17",830,541,fSmall,MUTED);
    RECT wave{48,116,1020,151}; drawWave(dc,wave);
    // redraw hero text over subtle waveform
    text(dc,L"Masterizacao com precisao. Som com identidade.",68,124,fBody,WHITE);
    EndPaint(hwnd,&ps);
}
void chooseInput() {
    wchar_t file[MAX_PATH]={}; OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=gWnd; ofn.lpstrFilter=L"Arquivos WAV (*.wav)\0*.wav\0Todos os arquivos\0*.*\0"; ofn.lpstrFile=file; ofn.nMaxFile=MAX_PATH; ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST; ofn.lpstrTitle=L"Selecionar arquivo para masterizacao";
    if(GetOpenFileNameW(&ofn)){ inputPath=file; outputPath.clear(); setStatus(L"Arquivo carregado. Escolha um preset e inicie."); }
}
void chooseOutput() {
    if(inputPath.empty()){MessageBoxW(gWnd,L"Selecione primeiro um arquivo WAV de entrada.",L"Resonanz Master",MB_ICONINFORMATION);return;}
    wchar_t file[MAX_PATH]={}; fs::path p(inputPath); std::wstring suggested=(p.parent_path()/(p.stem().wstring()+L" - Resonanz Master ("+widen(presets()[selectedPreset].name)+L").wav")).wstring(); wcsncpy_s(file,suggested.c_str(),_TRUNCATE);
    OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=gWnd; ofn.lpstrFilter=L"WAV 24-bit (*.wav)\0*.wav\0"; ofn.lpstrFile=file; ofn.nMaxFile=MAX_PATH; ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST; ofn.lpstrDefExt=L"wav"; ofn.lpstrTitle=L"Salvar arquivo masterizado";
    if(GetSaveFileNameW(&ofn)){outputPath=file;setStatus(L"Destino de saida definido.");}
}
void startMaster() {
    if(busy)return;
    if(inputPath.empty()){MessageBoxW(gWnd,L"Selecione um arquivo WAV antes de iniciar.",L"Resonanz Master",MB_ICONINFORMATION);return;}
    if(outputPath.empty()){fs::path p(inputPath);outputPath=(p.parent_path()/(p.stem().wstring()+L" - Resonanz Master ("+widen(presets()[selectedPreset].name)+L").wav")).wstring();}
    const std::string in=narrow(inputPath),out=narrow(outputPath); const Preset preset=presets()[selectedPreset];
    busy=true; completed=false; failed=false; setStatus(L"Analisando audio e aplicando a cadeia de masterizacao..."); InvalidateRect(gWnd,nullptr,FALSE);
    std::thread([in,out,preset](){
        try { Audio a=wav::load(in); if(a.frames()==0) throw std::runtime_error("O arquivo WAV esta vazio."); master(a,preset); wav::save(out,a); setStatus(L"Concluido! Arquivo masterizado salvo com sucesso.",true,false); }
        catch(const std::exception& e){setStatus(L"Falha: "+widen(e.what()),false,true);}
        busy=false; if(gWnd) PostMessageW(gWnd,WM_MASTER_DONE,0,0);
    }).detach();
}
LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_PAINT: paint(hwnd); return 0;
    case WM_ERASEBKGND:return 1;
    case WM_LBUTTONUP:{int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        if(y>=184&&y<=242&&x>=48&&x<=570)chooseInput();
        else if(y>=286&&y<=344&&x>=48&&x<=570)chooseOutput();
        else if(y>=238&&y<=276&&x>=624&&x<=1026){
            for(int i=0;i<(int)presets().size();++i){RECT tag=presetTagRect(i);
                if(x>=tag.left&&x<=tag.right&&y>=tag.top&&y<=tag.bottom){
                    selectedPreset=i; outputPath.clear();
                    setStatus(L"Preset "+widen(presets()[selectedPreset].name)+L" selecionado.");
                    InvalidateRect(hwnd,nullptr,FALSE); break;
                }
            }
        }
        else if(x>=604&&x<=1046&&y>=430&&y<=494)startMaster(); return 0;}
    case WM_MASTER_DONE:{InvalidateRect(hwnd,nullptr,FALSE); bool ok=false,err=false; std::wstring detail; {std::lock_guard<std::mutex> lock(stateMutex);ok=completed;err=failed;detail=statusText;} if(ok){std::wstring msg=L"Masterizacao concluida!\n\nArquivo salvo em:\n"+outputPath;MessageBoxW(hwnd,msg.c_str(),L"Resonanz Master",MB_ICONINFORMATION);}else if(err){MessageBoxW(hwnd,detail.c_str(),L"Erro na masterizacao",MB_ICONERROR);}return 0;}
    case WM_CLOSE: if(busy.load()){MessageBoxW(hwnd,L"A masterizacao ainda esta em andamento. Aguarde a conclusao antes de fechar.",L"Resonanz Master",MB_ICONINFORMATION);return 0;} break;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }return DefWindowProcW(hwnd,msg,wp,lp);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR,int show){
    fTitle=CreateFontW(29,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    fBody=CreateFontW(16,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    fSmall=CreateFontW(11,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    fButton=CreateFontW(15,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_SWISS,L"Segoe UI");
    WNDCLASSW wc{};wc.lpfnWndProc=WndProc;wc.hInstance=instance;wc.lpszClassName=L"ResonanzMasterWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&wc);
    const int windowW=1094, windowH=640;
    const int screenW=GetSystemMetrics(SM_CXSCREEN), screenH=GetSystemMetrics(SM_CYSCREEN);
    const int posX=std::max(0,(screenW-windowW)/2), posY=std::max(0,(screenH-windowH)/2);
    gWnd=CreateWindowExW(0,wc.lpszClassName,L"Resonanz Master | Audio Mastering Suite",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,posX,posY,windowW,windowH,nullptr,nullptr,instance,nullptr);
    if(!gWnd)return 1;ShowWindow(gWnd,show);UpdateWindow(gWnd);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return (int)msg.wParam;
}
