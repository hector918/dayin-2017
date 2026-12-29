#pragma once
#include <commctrl.h>
#include <richedit.h>
#include <mmsystem.h>
#include "voices.h"

enum { Open=101, Play, Halt, Previous, Next, Zoom, Print, Help, Smaller, Contrast, Continuous,
       AddMark, ReadMark, Voice, Model, ChangeBook, Leave, FocusText, ShowTree, UpLevel, DownLevel, Guide, PickFolder, Refresh, PickDisc, Recover,
       PrevSection,NextSection,Rewind,Forward,Slower,Faster,Normal,Quieter,Louder,ResetSize,
       Mark2,Mark3,Mark4,Mark5,SpeakList,TrackMenu,ShowPdf,About,Braille,Legacy,VoiceFaster,VoiceSlower,
       VoiceLouder,VoiceQuieter,ImportMarks,Sim20,Sim40,DirectStar,DotPrev,DotNext,DotCursor,DotRate,DotTest,OriginalDots,PluginInfo, LastAction, ShelfBase=1000 };
struct Action{int id;const wchar_t* label;};
static const Action actions[]={{Open,L"打开教材"},{Play,L"播放"},{Halt,L"停止"},
    {Previous,L"上一句"},{Next,L"下一句"},{Zoom,L"放大字体"},
    {Print,L"打印本节"},{Help,L"听按键说明"}};
inline HMENU createMenus(){
    auto bar=CreateMenu();
    auto group=[&](const wchar_t* name,std::initializer_list<Action> items){
        auto menu=CreatePopupMenu();
        for(auto a:items)AppendMenuW(menu,MF_STRING,a.id,a.label);
        AppendMenuW(bar,MF_POPUP,(UINT_PTR)menu,name);
    };
    group(L"文件(&F)",{{Open,L"打开教材…\tCtrl+O"},{PickFolder,L"打开教材文件夹…"},{PickDisc,L"打开光盘\tCtrl+L"},{Refresh,L"重新扫描教材"},{ChangeBook,L"切换教材"},{Print,L"打印本节…"},{Leave,L"退出"}});
    group(L"视图(&V)",{{ShowTree,L"导航栏"},{Zoom,L"放大字体\tCtrl+Z"},{ResetSize,L"恢复字体\tCtrl+R"},{Smaller,L"缩小字体"},{Contrast,L"高对比度"}});
    group(L"播放(&P)",{{Play,L"播放或暂停\t空格"},{Halt,L"停止\tEsc"},
        {Forward,L"快进 5 秒\tCtrl+→"},{Rewind,L"快退 5 秒\tCtrl+←"},
        {Faster,L"快放\tCtrl++"},{Slower,L"慢放\tCtrl+-"},{Normal,L"正常语速\tCtrl+N"},
        {Louder,L"增加音量\tCtrl+↑"},{Quieter,L"减少音量\tCtrl+↓"},{Recover,L"恢复声音"},{Continuous,L"连续播放"},{Voice,L"中文提示"},{Model,L"切换识别模型"},
        {VoiceFaster,L"提示语速加快"},{VoiceSlower,L"提示语速减慢"},{VoiceLouder,L"提示音量增大"},{VoiceQuieter,L"提示音量减小"}});
    group(L"导航(&N)",{{PrevSection,L"上一标题\t↑"},{NextSection,L"下一标题\t↓"},
        {Previous,L"上一句\t←"},{Next,L"下一句\t→"},{SpeakList,L"朗读目录"},{UpLevel,L"上一级"},{DownLevel,L"下一级"},{FocusText,L"目录与正文切换"}});
    group(L"书签(&B)",{{AddMark,L"添加书签\tCtrl+D"},{ReadMark,L"书签 1\tCtrl+1"},
        {Mark2,L"书签 2\tCtrl+2"},{Mark3,L"书签 3\tCtrl+3"},{Mark4,L"书签 4\tCtrl+4"},{Mark5,L"书签 5\tCtrl+5"},{ImportMarks,L"导入旧版书签…"}});
    group(L"帮助(&H)",{{Help,L"听按键说明"},{Guide,L"查看按键说明"},{ShowPdf,L"出版方说明书"},{About,L"关于"}});
    group(L"点显器",{{Braille,L"跟随当前文字（需读屏软件）"},{Sim20,L"模拟点显器 20 方"},{Sim40,L"模拟点显器 40 方"},
        {DirectStar,L"文星点显器 40 方（直连）"},{DotPrev,L"上一页盲文"},{DotNext,L"下一页盲文"},
        {DotCursor,L"切换光标形状"},{DotRate,L"切换闪烁速度"},{DotTest,L"测试点显器"},
        {Legacy,L"使用原配阅读器…"},{OriginalDots,L"优先使用原版中文盲文"},{PluginInfo,L"插件状态…"}});
    return bar;
}
inline void drawAction(DRAWITEMSTRUCT& d,bool contrast){
    HDC dc=d.hDC;int saved=SaveDC(dc);
    auto r=d.rcItem;
    bool pressed=d.itemState&ODS_SELECTED;
    FillRect(dc,&r,contrast?(HBRUSH)GetStockObject(BLACK_BRUSH):GetSysColorBrush(COLOR_BTNFACE));
    if(pressed||d.itemState&ODS_FOCUS)DrawEdge(dc,&r,pressed?EDGE_SUNKEN:EDGE_RAISED,BF_RECT);
    int sz=std::min(r.bottom,r.right)-4;
    SetMapMode(dc,MM_ANISOTROPIC);SetWindowExtEx(dc,32,32,nullptr);SetViewportExtEx(dc,sz,sz,nullptr);
    SetViewportOrgEx(dc,(r.right-sz)/2+pressed,(r.bottom-sz)/2+pressed,nullptr);
    SelectObject(dc,GetStockObject(DC_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));
    auto ink=[&](COLORREF c,COLORREF edge=RGB(27,77,120)){SetDCBrushColor(dc,contrast?RGB(255,240,90):c);SetDCPenColor(dc,contrast?RGB(0,0,0):edge);};
    auto poly=[&](std::initializer_list<POINT> p){Polygon(dc,p.begin(),int(p.size()));};
    auto blue=RGB(48,140,207);
    switch(d.CtlID){
        case Open:
            ink(RGB(255,224,107),RGB(154,105,15));poly({{2,6},{12,6},{15,9},{28,9},{28,26},{2,26}});
            ink(RGB(255,198,37),RGB(154,105,15));poly({{2,26},{6,13},{31,13},{27,26}});
            ink(RGB(62,168,68),RGB(38,107,45));poly({{15,23},{23,23},{23,19},{30,25},{23,31},{23,27},{15,27}});break;
        case Play:ink(blue);poly({{6,3},{28,16},{6,29}});break;
        case Halt:ink(RGB(224,65,47),RGB(142,28,15));poly({{10,2},{22,2},{30,10},{30,22},{22,30},{10,30},{2,22},{2,10}});
            ink(RGB(255,255,255));if(contrast)SetDCBrushColor(dc,RGB(0,0,0));Rectangle(dc,10,10,22,22);break;
        case Print:ink(RGB(255,255,255));Rectangle(dc,8,2,24,29);ink(RGB(148,167,186));Rectangle(dc,2,10,30,23);
            ink(RGB(255,255,255));Rectangle(dc,8,18,24,30);for(int y:{21,24,27}){MoveToEx(dc,11,y,nullptr);LineTo(dc,21,y);}break;
        case Previous:case Next:ink(RGB(180,223,251));Ellipse(dc,2,2,30,30);ink(blue);if(contrast)SetDCBrushColor(dc,RGB(0,0,0));
            if(d.CtlID==Next)poly({{12,8},{23,16},{12,24}});else poly({{20,8},{9,16},{20,24}});break;
        default:{
            bool help=d.CtlID==Help;
            if(help){ink(blue);Ellipse(dc,2,2,30,30);}
            HFONT f=CreateFontW(-22,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Arial");
            auto old=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,contrast&&!help?RGB(255,245,90):help&&!contrast?RGB(255,255,255):RGB(0,75,75));
            RECT box{0,0,32,32};DrawTextW(dc,help?L"?":L"Aa",-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            SelectObject(dc,old);DeleteObject(f);
        }
    }
    RestoreDC(dc,saved);
}
