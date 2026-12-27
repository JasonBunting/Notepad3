/******************************************************************************
*
*
* Notepad3
*
* Preview.cpp
*   Markdown preview: MD4C turns the text into HTML, litehtml lays it out,
*   Direct2D and DirectWrite draw it. One preview window shows the active
*   tab; every tab has its own mode (Source Only, Side by Side, Rendered Only).
*
* See License.txt for details about distribution and modification.
*
*
******************************************************************************/
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <unordered_map>
#include <memory>
#include <algorithm>
#include "scintilla.h"
#include "scilexer.h"
#include "litehtml.h"
#include "litehtml/el_text.h"
#include "litehtml/render_item.h"
#include "md4c-html.h"
// The C headers use flexible array members
#pragma warning(push)
#pragma warning(disable:4200)
extern "C" {
#include "helpers.h"
#include "dialogs.h"
#include "edit.h"
#include "styles.h"
#include "document.h"
#include "darkmode.h"
#include "session.h"
#include "notepad3.h"
#include "resource.h"
}
#pragma warning(pop)
#include "Preview.h"


extern "C" {
HWND hwndPreview   = NULL;
int  iPreviewSplit = 50;
int  iPreviewZoom  = 100;
extern HWND hwndMain;
extern HWND hwndEdit;
extern RECT rcEdit;
}

#define PREVIEW_CLASS   L"Notepad3Preview"
#define WM_PREVIEW_UPDATE (WM_APP + 0x50)   // re-arrange after a mode change
#define WM_PREVIEW_RENDER (WM_APP + 0x51)   // parse again
#define WM_PREVIEW_IMAGE  (WM_APP + 0x52)   // a web image arrived, lParam is the WebJob
#define WM_PREVIEW_OPENLINK (WM_APP + 0x53)   // open the document in linkFile
#define IDT_PREVIEW_TEXT  1
#define IDT_PREVIEW_IMAGES 2

// Commands of the bar for web images, sent to the preview window
#define IDM_PV_ALLOW      0x7100    // + index of the site, up to PV_MAXSITES
#define PV_MAXSITES       32
#define IDM_PV_ALLOWALL   0x7180
#define IDM_PV_HIDE       0x7181

// Test hooks: properties of the preview window, read by the test scripts
#define PROP_RENDERS  L"Notepad3PreviewRenders"   // number of times the text was parsed
#define PROP_MS       L"Notepad3PreviewMs"        // time of the last parse and layout, ms
#define PROP_HEIGHT   L"Notepad3PreviewHeight"    // height of the content in pixels
#define PROP_SCROLL   L"Notepad3PreviewScroll"    // scroll position in pixels
#define PROP_PAINTMS  L"Notepad3PreviewPaintMs"   // time of the last paint, ms
#define PROP_PARSEMS  L"Notepad3PreviewParseMs"   // of PROP_MS: Markdown to HTML and parsing the HTML
#define PROP_BLOCKED  L"Notepad3PreviewBlocked"   // number of sites whose images are not shown
#define PROP_BAR      L"Notepad3PreviewBar"       // height of the bar for web images in pixels
#define PROP_WEBIMGS  L"Notepad3PreviewWebImages" // number of web images downloaded and decoded
#define PROP_SELLEN   L"Notepad3PreviewSelection"  // number of characters selected
#define PROP_IMGKB    L"Notepad3PreviewImageKB"    // decoded size of all cached images, KiB
#define PROP_IMGNOTES L"Notepad3PreviewImageNotes" // images replaced by a note in the last parse
#define PROP_SELPAINT L"Notepad3PreviewSelPainted" // boxes of the selection drawn by the last paint


//=============================================================================
//
//  Colours and the built-in style sheet
//
struct Palette {
  const char *bg, *fg, *muted, *border, *borderMuted, *link, *codeBg, *inlineBg, *rowAlt, *accent;
};

static const Palette palLight = {
  "#ffffff", "#1f2328", "#59636e", "#d1d9e0", "#dde3e8", "#0969da", "#f6f8fa", "#eff1f3", "#f6f8fa", "#0969da" };
static const Palette palDark = {
  "#1e1e1e", "#e0e0e0", "#9a9a9a", "#454545", "#383838", "#4ea1ff", "#262626", "#333333", "#242424", "#3d8bfd" };

static const char szCss[] =
  "html { background-color: @bg; }\n"
  "body { margin: 0; padding: 16px 28px 24px 28px; color: @fg; background-color: @bg;"
  " font-family: 'Segoe UI', sans-serif; font-size: 16px; line-height: 1.5; }\n"
  "article { display: block; max-width: 980px; margin: 0 auto; }\n"
  "h1, h2, h3, h4, h5, h6 { margin-top: 24px; margin-bottom: 16px; font-weight: 600; line-height: 1.25; }\n"
  "h1 { font-size: 2em; padding-bottom: 0.3em; border-bottom: 1px solid @borderMuted; }\n"
  "h2 { font-size: 1.5em; padding-bottom: 0.3em; border-bottom: 1px solid @borderMuted; }\n"
  "h3 { font-size: 1.25em; } h4 { font-size: 1em; } h5 { font-size: 0.875em; }\n"
  "h6 { font-size: 0.85em; color: @muted; }\n"
  "p, blockquote, ul, ol, dl, table, pre, details { margin-top: 0; margin-bottom: 16px; }\n"
  "a { color: @link; text-decoration: none; }\n"
  "strong, b, th { font-weight: 600; }\n"
  "code, kbd, samp, tt { font-family: Consolas, monospace; font-size: 85%; }\n"
  "code { padding: 0.2em 0.4em; background-color: @inlineBg; border-radius: 6px; }\n"
  "pre { font-family: Consolas, monospace; font-size: 85%; line-height: 1.45; padding: 16px;"
  " background-color: @codeBg; border-radius: 6px; white-space: pre-wrap; }\n"
  "pre code { font-size: 100%; padding: 0; background-color: transparent; border-radius: 0; }\n"
  "blockquote { margin-left: 0; margin-right: 0; padding: 0 1em; color: @muted; border-left: 0.25em solid @border; }\n"
  "ul, ol { padding-left: 2em; }\n"
  "ul ul, ul ol, ol ol, ol ul { margin-top: 0; margin-bottom: 0; }\n"
  "li + li { margin-top: 0.25em; }\n"
  "hr { height: 0.25em; padding: 0; margin: 24px 0; background-color: @border; border: 0; }\n"
  // litehtml draws collapsed borders twice: every cell draws its right and bottom one
  "table { border-collapse: separate; border-spacing: 0; border-top: 1px solid @border; border-left: 1px solid @border; }\n"
  "th, td { padding: 6px 13px; border-right: 1px solid @border; border-bottom: 1px solid @border; }\n"
  "tr { background-color: @bg; }\n"
  "tr:nth-child(2n) { background-color: @rowAlt; }\n"
  "th[align=left], td[align=left] { text-align: left; }\n"
  "th[align=center], td[align=center] { text-align: center; }\n"
  "th[align=right], td[align=right] { text-align: right; }\n"
  "img { max-width: 100%; }\n"
  "del, s { text-decoration: line-through; }\n"
  "li.task-list-item { list-style-type: none; }\n"
  "input { display: inline-block; width: 13px; height: 13px; margin: 0 6px 0 -21px; vertical-align: -1px;"
  " border: 1px solid @muted; border-radius: 3px; background-color: @bg; }\n"
  "input[checked] { background-color: @accent; border-color: @accent; color: #ffffff; font-size: 11px; line-height: 13px; text-align: center; }\n"
  "input[checked]::before { content: \"\\2713\"; }\n"
  ".img-alt { color: @muted; font-style: italic; }\n"
  ".admonition-note, .admonition-tip, .admonition-important, .admonition-warning, .admonition-caution"
  " { padding: 0 1em; margin-bottom: 16px; border-left: 0.25em solid @accent; }\n"
  ".admonition-title { font-weight: 600; text-transform: capitalize; margin-bottom: 4px; }\n"
  ".footnotes { font-size: 0.85em; color: @muted; border-top: 1px solid @border; padding-top: 8px; }\n";

static std::string MakeCss(const Palette &p)
{
  struct { const char *name, *value; } vars[] = {
    { "@borderMuted", p.borderMuted }, { "@bg", p.bg }, { "@fg", p.fg }, { "@muted", p.muted },
    { "@border", p.border }, { "@link", p.link }, { "@codeBg", p.codeBg },
    { "@inlineBg", p.inlineBg }, { "@rowAlt", p.rowAlt }, { "@accent", p.accent } };
  std::string s = szCss;
  for (auto &v : vars) {
    size_t n = strlen(v.name), i = 0;
    while ((i = s.find(v.name,i)) != std::string::npos) {
      s.replace(i,n,v.value);
      i += strlen(v.value);
    }
  }
  return s;
}

static D2D1_COLOR_F ParseHex(const char *psz)
{
  unsigned v = strtoul(psz + 1,NULL,16);
  return D2D1::ColorF(((v >> 16) & 0xFF) / 255.f,((v >> 8) & 0xFF) / 255.f,(v & 0xFF) / 255.f);
}


//=============================================================================
//
//  Strings
//
static std::wstring Utf8ToWide(const char *s,int cb = -1)
{
  if (!s || !cb)
    return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8,0,s,cb,NULL,0);
  std::wstring w(n,L'\0');
  MultiByteToWideChar(CP_UTF8,0,s,cb,&w[0],n);
  if (cb == -1 && !w.empty())
    w.pop_back();
  return w;
}

static std::string WideToUtf8(const WCHAR *w,int cch = -1)
{
  if (!w || !cch)
    return std::string();
  int n = WideCharToMultiByte(CP_UTF8,0,w,cch,NULL,0,NULL,NULL);
  std::string s(n,'\0');
  WideCharToMultiByte(CP_UTF8,0,w,cch,&s[0],n,NULL,NULL);
  if (cch == -1 && !s.empty())
    s.pop_back();
  return s;
}

static bool StartsWithI(const char *s,const char *prefix)
{
  return _strnicmp(s,prefix,strlen(prefix)) == 0;
}


//=============================================================================
//
//  The litehtml container on Direct2D and DirectWrite
//
struct PreviewFont {
  IDWriteTextFormat *pFormat;
  float size, ascent, descent, height;
  bool  bUnderline, bStrike, bOverline;
  std::unordered_map<std::string,float> *pWidths;   // kept across renders, see widthCache
};

// Why an image is shown as a note instead
#define IMG_NOTE_NONE      0
#define IMG_NOTE_TOOLARGE  1   // its decoded size is over IMG_MAXDECODED (cx, cy are set)
#define IMG_NOTE_FILESIZE  2   // a local file over IMG_MAXFILE (cbFile is set)
#define IMG_NOTE_NOROOM    3   // would not fit into WEB_MAXCACHE now (cx, cy are set)

struct PreviewImage {
  IWICBitmapSource *pSource;   // 32bppPBGRA, NULL if it could not be decoded
  ID2D1Bitmap      *pBitmap;   // for the current render target
  UINT cx, cy;
  FILETIME ft;
  int    iNote;                // IMG_NOTE_*, when pSource is NULL
  UINT64 cbFile;
  UINT   uGen;                 // the last parse that used it, see uImageGen
};

// Images on the web, by URL. They are kept while the program runs.
struct WebImage {
  int   state;          // 0 loading, 1 loaded (or a note), 2 failed,
                        // 3 redirected to a site that is not allowed (blockedHost)
  DWORD dwTick;         // of the failure
  PreviewImage img;
  std::string blockedHost;
};

struct WebJob {
  std::string  url;     // the key in webImages
  std::wstring wurl;
  std::vector<BYTE> data;
  std::vector<std::string> allowed;   // vAllowed when it started, for redirects
  std::string  blockedHost;           // a redirect went to this site, which is not allowed
};

static std::map<std::string,WebImage> webImages;
static std::vector<std::string> vAllowed;          // sites whose images are downloaded, lower case
static std::vector<std::string> vSessionAllowed;   // those that could not be written to the settings file
static std::vector<std::string> vBlocked;          // sites of the shown document that are not allowed
static std::set<const DOCUMENT*> setBarHidden;     // tabs whose bar was dismissed
static size_t cbWeb = 0;                           // decoded size of webImages
static size_t cbLocal = 0;                         // decoded size of pc.images
static int    cWebLoaded = 0;
static UINT   uImageGen = 1;                       // counts the parses, see PreviewImage.uGen
static int    cImageNotes = 0;                     // in the last parse

class PreviewContainer : public litehtml::document_container
{
public:
  ID2D1Factory         *pD2D = NULL;
  IDWriteFactory       *pDW = NULL;
  IWICImagingFactory   *pWIC = NULL;
  IDWriteFontCollection *pFonts = NULL;
  ID2D1DCRenderTarget  *pRT = NULL;
  ID2D1SolidColorBrush *pBrush = NULL;
  IDWriteTextFormat    *pBarFormat = NULL;

  const DOCUMENT *pDoc = NULL;     // the tab whose text is shown
  litehtml::document::ptr doc;
  std::map<std::wstring,PreviewImage> images;
  std::string cursor;
  float cssWidth = 100, cssHeight = 100;
  int   cClips = 0;

  bool Init();
  bool EnsureTarget();
  void ReleaseTarget();
  void ClearImages();
  std::wstring ResolvePath(const char *src);
  PreviewImage *GetImage(const char *src);
  PreviewImage *GetWebImage(const std::string &url);
  void Decode(IWICBitmapDecoder *pDecoder,PreviewImage &img);
  ID2D1SolidColorBrush *Brush(const litehtml::web_color &c);
  void FillRoundRect(const litehtml::position &pos,const litehtml::border_radiuses &r);
  std::wstring FindFamily(const std::string &list);

  // litehtml::document_container
  litehtml::uint_ptr create_font(const litehtml::font_description &descr,const litehtml::document *doc,litehtml::font_metrics *fm) override;
  void delete_font(litehtml::uint_ptr hFont) override;
  litehtml::pixel_t text_width(const char *text,litehtml::uint_ptr hFont) override;
  void draw_text(litehtml::uint_ptr hdc,const char *text,litehtml::uint_ptr hFont,litehtml::web_color color,const litehtml::position &pos) override;
  litehtml::pixel_t pt_to_px(float pt) const override { return pt * 96.f / 72.f; }
  litehtml::pixel_t get_default_font_size() const override { return 16; }
  const char *get_default_font_name() const override { return "Segoe UI"; }
  void draw_list_marker(litehtml::uint_ptr hdc,const litehtml::list_marker &marker) override;
  void load_image(const char *src,const char *baseurl,bool redraw_on_ready) override;
  void get_image_size(const char *src,const char *baseurl,litehtml::size &sz) override;
  void draw_image(litehtml::uint_ptr hdc,const litehtml::background_layer &layer,const std::string &url,const std::string &base_url) override;
  void draw_solid_fill(litehtml::uint_ptr hdc,const litehtml::background_layer &layer,const litehtml::web_color &color) override;
  void draw_linear_gradient(litehtml::uint_ptr,const litehtml::background_layer &,const litehtml::background_layer::linear_gradient &) override {}
  void draw_radial_gradient(litehtml::uint_ptr,const litehtml::background_layer &,const litehtml::background_layer::radial_gradient &) override {}
  void draw_conic_gradient(litehtml::uint_ptr,const litehtml::background_layer &,const litehtml::background_layer::conic_gradient &) override {}
  void draw_borders(litehtml::uint_ptr hdc,const litehtml::borders &borders,const litehtml::position &draw_pos,bool root) override;
  void set_caption(const char *) override {}
  void set_base_url(const char *) override {}
  void link(const std::shared_ptr<litehtml::document> &,const litehtml::element::ptr &) override {}
  void on_anchor_click(const char *url,const litehtml::element::ptr &el) override;
  void on_mouse_event(const litehtml::element::ptr &,litehtml::mouse_event) override {}
  void set_cursor(const char *c) override { cursor = c ? c : ""; }
  void transform_text(litehtml::string &text,litehtml::text_transform tt) override;
  void import_css(litehtml::string &,const litehtml::string &,litehtml::string &) override {}
  void set_clip(const litehtml::position &pos,const litehtml::border_radiuses &bdr_radius) override;
  void del_clip() override;
  void get_viewport(litehtml::position &viewport) const override;
  litehtml::element::ptr create_element(const char *tag_name,const litehtml::string_map &attributes,const std::shared_ptr<litehtml::document> &doc) override;
  void get_media_features(litehtml::media_features &media) const override;
  void get_language(litehtml::string &language,litehtml::string &culture) const override { language = "en"; culture = ""; }
};

static PreviewContainer pc;

// Word widths by font, kept while the text is parsed again and again
typedef std::unordered_map<std::string,float> WidthMap;
static std::unordered_map<std::string,WidthMap> widthCache;
static size_t cWidths = 0;


bool PreviewContainer::Init()
{
  if (pD2D)
    return true;
  CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
  if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&pD2D)))
    return false;
  if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)&pDW)))
    return false;
  pDW->GetSystemFontCollection(&pFonts,FALSE);
  CoCreateInstance(CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&pWIC));
  return true;
}

bool PreviewContainer::EnsureTarget()
{
  if (pRT)
    return true;
  D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
    D2D1_RENDER_TARGET_TYPE_DEFAULT,
    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
  if (FAILED(pD2D->CreateDCRenderTarget(&props,&pRT)))
    return false;
  pRT->CreateSolidColorBrush(D2D1::ColorF(0),&pBrush);
  return true;
}

void PreviewContainer::ReleaseTarget()
{
  for (auto &i : images)
    if (i.second.pBitmap) {
      i.second.pBitmap->Release();
      i.second.pBitmap = NULL;
    }
  for (auto &i : webImages)
    if (i.second.img.pBitmap) {
      i.second.img.pBitmap->Release();
      i.second.img.pBitmap = NULL;
    }
  if (pBrush) { pBrush->Release(); pBrush = NULL; }
  if (pRT) { pRT->Release(); pRT = NULL; }
}

void PreviewContainer::ClearImages()
{
  for (auto &i : images) {
    if (i.second.pBitmap) i.second.pBitmap->Release();
    if (i.second.pSource) i.second.pSource->Release();
  }
  images.clear();
  cbLocal = 0;
}

ID2D1SolidColorBrush *PreviewContainer::Brush(const litehtml::web_color &c)
{
  pBrush->SetColor(D2D1::ColorF(c.red / 255.f,c.green / 255.f,c.blue / 255.f,c.alpha / 255.f));
  return pBrush;
}


//  Fonts ----------------------------------------------------------------------

std::wstring PreviewContainer::FindFamily(const std::string &list)
{
  size_t i = 0;
  while (i <= list.size()) {
    size_t j = list.find(',',i);
    if (j == std::string::npos)
      j = list.size();
    std::string name = list.substr(i,j - i);
    i = j + 1;
    name.erase(0,name.find_first_not_of(" \t\"'"));
    name.erase(name.find_last_not_of(" \t\"'") + 1);
    if (name.empty())
      continue;
    std::string lower = name;
    std::transform(lower.begin(),lower.end(),lower.begin(),[](char ch) { return (char)tolower((unsigned char)ch); });
    if (lower == "sans-serif" || lower == "system-ui" || lower == "-apple-system" || lower == "blinkmacsystemfont" || lower == "ui-sans-serif")
      return L"Segoe UI";
    if (lower == "serif" || lower == "ui-serif")
      return L"Times New Roman";
    if (lower == "monospace" || lower == "ui-monospace")
      return L"Consolas";
    if (lower == "cursive")
      return L"Comic Sans MS";
    std::wstring w = Utf8ToWide(name.c_str());
    UINT32 index;
    BOOL bExists = FALSE;
    if (pFonts && SUCCEEDED(pFonts->FindFamilyName(w.c_str(),&index,&bExists)) && bExists)
      return w;
  }
  return L"Segoe UI";
}

litehtml::uint_ptr PreviewContainer::create_font(const litehtml::font_description &descr,const litehtml::document *,litehtml::font_metrics *fm)
{
  std::wstring family = FindFamily(descr.family);
  DWRITE_FONT_WEIGHT weight = (DWRITE_FONT_WEIGHT)std::min(std::max(descr.weight,100),900);
  DWRITE_FONT_STYLE style = (descr.style == litehtml::font_style_italic) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
  float size = std::max((float)descr.size,1.f);

  PreviewFont *pf = new PreviewFont();
  pf->size = size;
  pf->pWidths = &widthCache[descr.hash()];
  pf->bUnderline = (descr.decoration_line & litehtml::text_decoration_line_underline) != 0;
  pf->bStrike = (descr.decoration_line & litehtml::text_decoration_line_line_through) != 0;
  pf->bOverline = (descr.decoration_line & litehtml::text_decoration_line_overline) != 0;

  // Metrics of the matching font
  DWRITE_FONT_METRICS m = { 0 };
  UINT32 index;
  BOOL bExists = FALSE;
  if (SUCCEEDED(pFonts->FindFamilyName(family.c_str(),&index,&bExists)) && bExists) {
    IDWriteFontFamily *pFamily;
    if (SUCCEEDED(pFonts->GetFontFamily(index,&pFamily))) {
      IDWriteFont *pFont;
      if (SUCCEEDED(pFamily->GetFirstMatchingFont(weight,DWRITE_FONT_STRETCH_NORMAL,style,&pFont))) {
        pFont->GetMetrics(&m);
        pFont->Release();
      }
      pFamily->Release();
    }
  }
  if (!m.designUnitsPerEm) {
    m.designUnitsPerEm = 2048; m.ascent = 2210; m.descent = 514; m.lineGap = 0; m.xHeight = 1024;
  }
  float em = (float)m.designUnitsPerEm;
  pf->ascent = m.ascent * size / em;
  pf->descent = m.descent * size / em;
  pf->height = (m.ascent + m.descent + m.lineGap) * size / em;

  pDW->CreateTextFormat(family.c_str(),NULL,weight,style,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",&pf->pFormat);
  if (!pf->pFormat) {
    delete pf;
    return 0;
  }
  pf->pFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  // The baseline at the same place litehtml expects it: height - descent
  pf->pFormat->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,pf->height,pf->height - pf->descent);

  if (fm) {
    fm->font_size = size;
    fm->ascent = pf->ascent;
    fm->descent = pf->descent;
    fm->height = pf->height;
    fm->x_height = m.xHeight ? m.xHeight * size / em : size / 2;
    fm->draw_spaces = (pf->bUnderline || pf->bStrike || pf->bOverline);
    fm->sub_shift = size / 5;
    fm->super_shift = size / 3;
    fm->ch_width = text_width("0",(litehtml::uint_ptr)pf);
  }
  return (litehtml::uint_ptr)pf;
}

void PreviewContainer::delete_font(litehtml::uint_ptr hFont)
{
  PreviewFont *pf = (PreviewFont*)hFont;
  if (pf) {
    pf->pFormat->Release();
    delete pf;
  }
}

litehtml::pixel_t PreviewContainer::text_width(const char *text,litehtml::uint_ptr hFont)
{
  PreviewFont *pf = (PreviewFont*)hFont;
  if (!pf || !text || !*text)
    return 0;
  auto it = pf->pWidths->find(text);
  if (it != pf->pWidths->end())
    return it->second;
  std::wstring w = Utf8ToWide(text);
  float cx = 0;
  IDWriteTextLayout *pLayout;
  if (SUCCEEDED(pDW->CreateTextLayout(w.c_str(),(UINT32)w.size(),pf->pFormat,100000.f,1000.f,&pLayout))) {
    DWRITE_TEXT_METRICS tm;
    if (SUCCEEDED(pLayout->GetMetrics(&tm)))
      cx = tm.widthIncludingTrailingWhitespace;
    pLayout->Release();
  }
  pf->pWidths->emplace(text,cx);
  cWidths++;
  return cx;
}

void PreviewContainer::draw_text(litehtml::uint_ptr hdc,const char *text,litehtml::uint_ptr hFont,litehtml::web_color color,const litehtml::position &pos)
{
  PreviewFont *pf = (PreviewFont*)hFont;
  ID2D1RenderTarget *pT = (ID2D1RenderTarget*)hdc;
  if (!pf || !text || !*text)
    return;
  std::wstring w = Utf8ToWide(text);
  IDWriteTextLayout *pLayout;
  if (FAILED(pDW->CreateTextLayout(w.c_str(),(UINT32)w.size(),pf->pFormat,100000.f,pf->height,&pLayout)))
    return;
  DWRITE_TEXT_RANGE r = { 0,(UINT32)w.size() };
  if (pf->bUnderline)
    pLayout->SetUnderline(TRUE,r);
  if (pf->bStrike)
    pLayout->SetStrikethrough(TRUE,r);
  pT->DrawTextLayout(D2D1::Point2F(pos.x,pos.y),pLayout,Brush(color),D2D1_DRAW_TEXT_OPTIONS_NONE);
  if (pf->bOverline)
    pT->FillRectangle(D2D1::RectF(pos.x,pos.y,pos.x + pos.width,pos.y + std::max(pf->size / 16,1.f)),pBrush);
  pLayout->Release();
}

void PreviewContainer::transform_text(litehtml::string &text,litehtml::text_transform tt)
{
  std::wstring w = Utf8ToWide(text.c_str());
  if (w.empty())
    return;
  if (tt == litehtml::text_transform_uppercase)
    CharUpperBuffW(&w[0],(DWORD)w.size());
  else if (tt == litehtml::text_transform_lowercase)
    CharLowerBuffW(&w[0],(DWORD)w.size());
  else if (tt == litehtml::text_transform_capitalize)
    CharUpperBuffW(&w[0],1);
  text = WideToUtf8(w.c_str());
}


//  Shapes ---------------------------------------------------------------------

void PreviewContainer::FillRoundRect(const litehtml::position &pos,const litehtml::border_radiuses &r)
{
  D2D1_RECT_F rc = D2D1::RectF(pos.left(),pos.top(),pos.right(),pos.bottom());
  float rad = std::max(std::max(r.top_left_x,r.top_right_x),std::max(r.bottom_left_x,r.bottom_right_x));
  if (rad > 0)
    pRT->FillRoundedRectangle(D2D1::RoundedRect(rc,rad,rad),pBrush);
  else
    pRT->FillRectangle(rc,pBrush);
}

void PreviewContainer::draw_solid_fill(litehtml::uint_ptr,const litehtml::background_layer &layer,const litehtml::web_color &color)
{
  if (color.alpha == 0)
    return;
  Brush(color);
  pRT->PushAxisAlignedClip(D2D1::RectF(layer.clip_box.left(),layer.clip_box.top(),layer.clip_box.right(),layer.clip_box.bottom()),D2D1_ANTIALIAS_MODE_ALIASED);
  FillRoundRect(layer.border_box,layer.border_radius);
  pRT->PopAxisAlignedClip();
}

void PreviewContainer::draw_borders(litehtml::uint_ptr,const litehtml::borders &b,const litehtml::position &p,bool)
{
  float x0 = p.left(), y0 = p.top(), x1 = p.right(), y1 = p.bottom();
  const litehtml::border_radiuses &r = b.radius;
  float rad = std::max(std::max(r.top_left_x,r.top_right_x),std::max(r.bottom_left_x,r.bottom_right_x));
  auto visible = [](const litehtml::border &e) {
    return e.width > 0 && e.style != litehtml::border_style_none && e.style != litehtml::border_style_hidden && e.color.alpha != 0;
  };

  // The same border on all sides, rounded
  if (rad > 0 && visible(b.left) && b.left.width == b.top.width && b.left.width == b.right.width &&
      b.left.width == b.bottom.width && b.left.color == b.top.color && b.left.color == b.right.color &&
      b.left.color == b.bottom.color) {
    float w = b.left.width;
    D2D1_RECT_F rc = D2D1::RectF(x0 + w / 2,y0 + w / 2,x1 - w / 2,y1 - w / 2);
    pRT->DrawRoundedRectangle(D2D1::RoundedRect(rc,std::max(rad - w / 2,0.f),std::max(rad - w / 2,0.f)),Brush(b.left.color),w);
    return;
  }
  if (visible(b.top))
    pRT->FillRectangle(D2D1::RectF(x0,y0,x1,y0 + b.top.width),Brush(b.top.color));
  if (visible(b.bottom))
    pRT->FillRectangle(D2D1::RectF(x0,y1 - b.bottom.width,x1,y1),Brush(b.bottom.color));
  if (visible(b.left))
    pRT->FillRectangle(D2D1::RectF(x0,y0,x0 + b.left.width,y1),Brush(b.left.color));
  if (visible(b.right))
    pRT->FillRectangle(D2D1::RectF(x1 - b.right.width,y0,x1,y1),Brush(b.right.color));
}

void PreviewContainer::draw_list_marker(litehtml::uint_ptr hdc,const litehtml::list_marker &marker)
{
  if (!marker.image.empty()) {
    litehtml::background_layer layer;
    layer.border_box = layer.clip_box = layer.origin_box = marker.pos;
    layer.repeat = litehtml::background_repeat_no_repeat;
    draw_image(hdc,layer,marker.image,marker.baseurl ? marker.baseurl : "");
    return;
  }
  const litehtml::position &p = marker.pos;
  Brush(marker.color);
  D2D1_ELLIPSE e = D2D1::Ellipse(D2D1::Point2F(p.x + p.width / 2,p.y + p.height / 2),p.width / 2,p.height / 2);
  switch (marker.marker_type) {
    case litehtml::list_style_type_circle:
      pRT->DrawEllipse(D2D1::Ellipse(e.point,e.radiusX - 0.5f,e.radiusY - 0.5f),pBrush,1.f);
      break;
    case litehtml::list_style_type_disc:
      pRT->FillEllipse(e,pBrush);
      break;
    case litehtml::list_style_type_square:
      pRT->FillRectangle(D2D1::RectF(p.left(),p.top(),p.right(),p.bottom()),pBrush);
      break;
    default:
      break;
  }
}

void PreviewContainer::set_clip(const litehtml::position &pos,const litehtml::border_radiuses &)
{
  pRT->PushAxisAlignedClip(D2D1::RectF(pos.left(),pos.top(),pos.right(),pos.bottom()),D2D1_ANTIALIAS_MODE_ALIASED);
  cClips++;
}

void PreviewContainer::del_clip()
{
  if (cClips > 0) {
    pRT->PopAxisAlignedClip();
    cClips--;
  }
}


//  Web images -----------------------------------------------------------------
//
//  An image on the web is downloaded only if its site is listed in
//  [Settings2] PreviewImageHosts of the settings file. An entry also stands
//  for its subdomains, and * for every site. For other sites the alt text is
//  shown, and a bar at the top of the preview offers to add them to the list.
//  Downloads run on worker threads, without cookies or credentials.

#define WEB_MAXBYTES   (16*1024*1024)    // of one download
#define WEB_MAXCACHE   (192*1024*1024)   // decoded, web and local images together
#define WEB_RETRY      60000             // ms until a failed download is tried again
#define WEB_MAXREDIRECTS 5               // followed for one image, each to an allowed site
#define IMG_MAXDECODED ((UINT64)50*1024*1024)   // of one image: width * height * 4
#define IMG_MAXFILE    ((UINT64)50*1024*1024)   // of a local image file

static void LoadAllowedHosts()
{
  WCHAR tch[4096] = L"";
  vAllowed = vSessionAllowed;
  if (lstrlen(szIniFile))
    GetPrivateProfileStringW(L"Settings2",L"PreviewImageHosts",L"",tch,COUNTOF(tch),szIniFile);
  CharLowerW(tch);
  std::string s = WideToUtf8(tch,lstrlen(tch));
  size_t i = 0;
  while (i < s.size()) {
    size_t j = s.find_first_of(" ,;\t",i);
    if (j == std::string::npos)
      j = s.size();
    if (j > i) {
      std::string h = s.substr(i,j - i);
      if (std::find(vAllowed.begin(),vAllowed.end(),h) == vAllowed.end())
        vAllowed.push_back(h);
    }
    i = j + 1;
  }
}

static bool IsHostIn(const std::vector<std::string> &list,const std::string &host)
{
  for (const std::string &e : list) {
    if (e == "*" || e == host)
      return true;
    if (host.size() > e.size() && host[host.size() - e.size() - 1] == '.' &&
        host.compare(host.size() - e.size(),e.size(),e) == 0)
      return true;
  }
  return false;
}

static bool IsHostAllowed(const std::string &host)
{
  return IsHostIn(vAllowed,host);
}

// Adds a site to the list in the settings file; without one, until the program ends
static void AllowHost(const std::string &host)
{
  LoadAllowedHosts();
  if (std::find(vAllowed.begin(),vAllowed.end(),host) != vAllowed.end())
    return;
  bool bSaved = false;
  if (lstrlen(szIniFile)) {
    WCHAR tch[4096] = L"";
    GetPrivateProfileStringW(L"Settings2",L"PreviewImageHosts",L"",tch,COUNTOF(tch) - 300,szIniFile);
    StrTrimW(tch,L" \t");
    std::wstring w = tch;
    if (!w.empty())
      w += L" ";
    w += Utf8ToWide(host.c_str());
    bSaved = WritePrivateProfileStringW(L"Settings2",L"PreviewImageHosts",w.c_str(),szIniFile) != 0;
  }
  if (!bSaved)
    vSessionAllowed.push_back(host);
  LoadAllowedHosts();
}

// The URL of an image on the web, or nothing
static std::string WebUrl(const char *src)
{
  if (!src)
    return std::string();
  if (StartsWithI(src,"http://") || StartsWithI(src,"https://"))
    return src;
  if (StartsWithI(src,"//"))
    return std::string("https:") + src;
  return std::string();
}

static std::string HostOf(const std::wstring &wurl)
{
  URL_COMPONENTS uc;
  WCHAR tchHost[256] = L"";
  ZeroMemory(&uc,sizeof(uc));
  uc.dwStructSize = sizeof(uc);
  uc.lpszHostName = tchHost;
  uc.dwHostNameLength = COUNTOF(tchHost);
  if (!WinHttpCrackUrl(wurl.c_str(),0,0,&uc))
    return std::string();
  CharLowerW(tchHost);
  return WideToUtf8(tchHost,lstrlen(tchHost));
}

// One GET request, redirects are not followed. The body of a 200 response
// goes to data, at most WEB_MAXBYTES. false if there is no complete response.
struct HttpReply {
  DWORD dwStatus;
  std::wstring location;   // of a redirect, as sent: may be relative
};

static bool HttpGet(const std::wstring &wurl,HttpReply &r,std::vector<BYTE> &data)
{
  bool ok = false;
  URL_COMPONENTS uc;
  WCHAR tchHost[256] = L"";
  ZeroMemory(&uc,sizeof(uc));
  uc.dwStructSize = sizeof(uc);
  uc.lpszHostName = tchHost;
  uc.dwHostNameLength = COUNTOF(tchHost);
  uc.dwUrlPathLength = (DWORD)-1;    // a pointer into the URL: the path and the query
  r.dwStatus = 0;
  r.location.clear();
  data.clear();
  if (!WinHttpCrackUrl(wurl.c_str(),0,0,&uc))
    return false;
  HINTERNET hSession = WinHttpOpen(L"Notepad3",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
  if (!hSession)
    hSession = WinHttpOpen(L"Notepad3",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
  if (!hSession)
    return false;
  WinHttpSetTimeouts(hSession,10000,10000,15000,15000);
  HINTERNET hConnect = WinHttpConnect(hSession,tchHost,uc.nPort,0);
  HINTERNET hRequest = hConnect ? WinHttpOpenRequest(hConnect,L"GET",
    (uc.lpszUrlPath && *uc.lpszUrlPath) ? uc.lpszUrlPath : L"/",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,
    (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0) : NULL;
  if (hRequest) {
    DWORD dw = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    WinHttpSetOption(hRequest,WINHTTP_OPTION_DISABLE_FEATURE,&dw,sizeof(dw));
    // Every site is checked before it is contacted, see WebThread()
    dw = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (WinHttpSetOption(hRequest,WINHTTP_OPTION_REDIRECT_POLICY,&dw,sizeof(dw))) {
      DWORD cb = sizeof(r.dwStatus);
      if (WinHttpSendRequest(hRequest,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) &&
          WinHttpReceiveResponse(hRequest,NULL) &&
          WinHttpQueryHeaders(hRequest,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&r.dwStatus,&cb,WINHTTP_NO_HEADER_INDEX)) {
        if (r.dwStatus >= 300 && r.dwStatus < 400) {
          WCHAR tchLoc[2048];
          cb = sizeof(tchLoc);
          if (WinHttpQueryHeaders(hRequest,WINHTTP_QUERY_LOCATION,WINHTTP_HEADER_NAME_BY_INDEX,tchLoc,&cb,WINHTTP_NO_HEADER_INDEX))
            r.location = tchLoc;
          ok = true;
        }
        else if (r.dwStatus == 200) {
          std::vector<BYTE> buf(32768);
          ok = true;
          for (;;) {
            DWORD n = 0;
            if (!WinHttpReadData(hRequest,buf.data(),(DWORD)buf.size(),&n) || data.size() + n > WEB_MAXBYTES) {
              ok = false;
              break;
            }
            if (!n)
              break;
            data.insert(data.end(),buf.begin(),buf.begin() + n);
          }
        }
        else
          ok = true;
      }
    }
    WinHttpCloseHandle(hRequest);
  }
  if (hConnect) WinHttpCloseHandle(hConnect);
  WinHttpCloseHandle(hSession);
  if (!ok)
    data.clear();
  return ok;
}

#ifdef _DEBUG
static std::string ReadTextFile(LPCWSTR lpszFile)
{
  std::string s;
  HANDLE h = CreateFileW(lpszFile,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
  if (h != INVALID_HANDLE_VALUE) {
    DWORD cb = GetFileSize(h,NULL), cbRead = 0;
    if (cb != INVALID_FILE_SIZE && cb <= WEB_MAXBYTES) {
      s.resize(cb);
      if (!ReadFile(h,cb ? &s[0] : NULL,cb,&cbRead,NULL))
        cbRead = 0;
      s.resize(cbRead);
    }
    CloseHandle(h);
  }
  return s;
}

// Test hook: with the environment variable NP3_TEST_WEBMOCK naming a file,
// no request goes to the network. Each line of the file is
//   <url> <status> <location of a redirect, or the file with the body of a 200>
// and other URLs get 404. NP3_TEST_WEBLOG names a file that gets every
// requested URL, one per line.
static bool MockGet(const std::wstring &wurl,HttpReply &r,std::vector<BYTE> &data,LPCWSTR lpszMock)
{
  WCHAR tchLog[MAX_PATH];
  if (GetEnvironmentVariableW(L"NP3_TEST_WEBLOG",tchLog,COUNTOF(tchLog))) {
    HANDLE h = CreateFileW(tchLog,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,0,NULL);
    if (h != INVALID_HANDLE_VALUE) {
      std::string line = WideToUtf8(wurl.c_str(),(int)wurl.size()) + "\n";
      DWORD cb;
      WriteFile(h,line.data(),(DWORD)line.size(),&cb,NULL);
      CloseHandle(h);
    }
  }
  r.dwStatus = 404;
  r.location.clear();
  data.clear();
  std::string url = WideToUtf8(wurl.c_str(),(int)wurl.size());
  std::string mock = ReadTextFile(lpszMock);
  size_t i = 0;
  while (i < mock.size()) {
    size_t j = mock.find('\n',i);
    if (j == std::string::npos)
      j = mock.size();
    std::string line = mock.substr(i,j - i);
    i = j + 1;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
      line.pop_back();
    size_t a = line.find(' '), c = (a == std::string::npos) ? a : line.find(' ',a + 1);
    if (c == std::string::npos || line.compare(0,a,url) != 0 || a != url.size())
      continue;
    r.dwStatus = (DWORD)atoi(line.substr(a + 1,c - a - 1).c_str());
    std::wstring arg = Utf8ToWide(line.substr(c + 1).c_str());
    if (r.dwStatus >= 300 && r.dwStatus < 400)
      r.location = arg;
    else if (r.dwStatus == 200) {
      std::string body = ReadTextFile(arg.c_str());
      data.assign(body.begin(),body.end());
    }
    break;
  }
  return true;
}
#endif

static bool WebGet(const std::wstring &wurl,HttpReply &r,std::vector<BYTE> &data)
{
#ifdef _DEBUG
  WCHAR tchMock[MAX_PATH];
  if (GetEnvironmentVariableW(L"NP3_TEST_WEBMOCK",tchMock,COUNTOF(tchMock)))
    return MockGet(wurl,r,data,tchMock);
#endif
  return HttpGet(wurl,r,data);
}

static bool IsHttps(const std::wstring &wurl)
{
  return _wcsnicmp(wurl.c_str(),L"https://",8) == 0;
}

// Downloads an image. Redirects are followed by hand, at most
// WEB_MAXREDIRECTS, and only to sites that are allowed: another site stops
// the download, and is offered in the bar (job->blockedHost). So are loops,
// and a redirect from https to http.
static DWORD WINAPI WebThread(LPVOID pv)
{
  WebJob *job = (WebJob*)pv;
  bool ok = false;
  std::wstring wurl = job->wurl;
  std::set<std::wstring> seen;
  seen.insert(wurl);

  for (int iHop = 0; ; iHop++) {
    HttpReply r;
    if (!WebGet(wurl,r,job->data))
      break;
    if (r.dwStatus == 200) {
      ok = true;
      break;
    }
    if (!(r.dwStatus == 301 || r.dwStatus == 302 || r.dwStatus == 303 || r.dwStatus == 307 || r.dwStatus == 308) ||
        r.location.empty() || iHop >= WEB_MAXREDIRECTS)
      break;

    // Relative to the URL that answered
    WCHAR tchNext[2048];
    DWORD cch = COUNTOF(tchNext);
    if (FAILED(UrlCombineW(wurl.c_str(),r.location.c_str(),tchNext,&cch,0)))
      break;
    std::wstring next = tchNext;
    size_t f = next.find(L'#');
    if (f != std::wstring::npos)
      next.erase(f);
    if (_wcsnicmp(next.c_str(),L"http://",7) != 0 && !IsHttps(next))
      break;
    if (IsHttps(wurl) && !IsHttps(next))
      break;                      // no downgrade
    if (!seen.insert(next).second)
      break;                      // a loop
    std::string host = HostOf(next);
    if (host.empty())
      break;
    if (!IsHostIn(job->allowed,host)) {
      job->blockedHost = host;
      break;
    }
    wurl = next;
  }

  if (!ok)
    job->data.clear();
  if (!hwndPreview || !PostMessage(hwndPreview,WM_PREVIEW_IMAGE,0,(LPARAM)job))
    delete job;
  return 0;
}

// The image if it has arrived. Otherwise starts the download if the site is
// allowed, or notes the site for the bar.
PreviewImage *PreviewContainer::GetWebImage(const std::string &url)
{
  auto it = webImages.find(url);
  if (it != webImages.end()) {
    it->second.img.uGen = uImageGen;
    if (it->second.state == 1)
      return &it->second.img;
    // Redirected to a site that is not allowed: in the bar like the others,
    // tried again once it is allowed
    if (it->second.state == 3) {
      if (!IsHostAllowed(it->second.blockedHost)) {
        if (std::find(vBlocked.begin(),vBlocked.end(),it->second.blockedHost) == vBlocked.end())
          vBlocked.push_back(it->second.blockedHost);
        return NULL;
      }
    }
    else if (it->second.state == 0 || GetTickCount() - it->second.dwTick < WEB_RETRY)
      return NULL;
    webImages.erase(it);
  }

  std::wstring wurl = Utf8ToWide(url.c_str());
  size_t f = wurl.find(L'#');
  if (f != std::wstring::npos)
    wurl.erase(f);
  std::string host = HostOf(wurl);
  if (host.empty())
    return NULL;
  if (!IsHostAllowed(host)) {
    if (std::find(vBlocked.begin(),vBlocked.end(),host) == vBlocked.end())
      vBlocked.push_back(host);
    return NULL;
  }

  WebImage wi = {};
  wi.img.uGen = uImageGen;
  WebJob *job = new WebJob;
  job->url = url;
  job->wurl = wurl;
  job->allowed = vAllowed;
  if (!QueueUserWorkItem(WebThread,job,WT_EXECUTELONGFUNCTION)) {
    delete job;
    wi.state = 2;
    wi.dwTick = GetTickCount();
  }
  webImages[url] = wi;
  return NULL;
}

// A download ended, on the window's thread. Returns true if there is an image to show.
static bool WebImageArrived(WebJob *job)
{
  bool bLoaded = false;
  auto it = webImages.find(job->url);
  if (it != webImages.end() && it->second.state == 0) {
    WebImage &wi = it->second;
    wi.state = 2;
    wi.dwTick = GetTickCount();
    if (!job->blockedHost.empty()) {
      // Parsed again, which puts the site into the bar
      wi.state = 3;
      wi.blockedHost = job->blockedHost;
      bLoaded = true;
    }
    else if (!job->data.empty() && pc.pWIC) {
      IStream *pStream = SHCreateMemStream(job->data.data(),(UINT)job->data.size());
      IWICBitmapDecoder *pDecoder = NULL;
      if (pStream && SUCCEEDED(pc.pWIC->CreateDecoderFromStream(pStream,NULL,WICDecodeMetadataCacheOnLoad,&pDecoder)))
        pc.Decode(pDecoder,wi.img);
      if (pDecoder) pDecoder->Release();
      if (pStream) pStream->Release();
      if (wi.img.pSource) {
        wi.state = 1;
        cbWeb += (size_t)wi.img.cx * wi.img.cy * 4;
        cWebLoaded++;
        bLoaded = true;
      }
      // Too large: a note is shown, the download is not repeated
      else if (wi.img.iNote != IMG_NOTE_NONE) {
        wi.state = 1;
        bLoaded = true;
      }
    }
  }
  delete job;
  return bLoaded;
}

// Empties the cache when it has grown large. Downloads under way are kept.
static void TrimWebImages()
{
  // Images that had no room may fit for another document
  for (auto it = webImages.begin(); it != webImages.end(); ) {
    if (it->second.state == 1 && it->second.img.iNote == IMG_NOTE_NOROOM)
      it = webImages.erase(it);
    else
      ++it;
  }
  if (cbWeb <= WEB_MAXCACHE)
    return;
  for (auto it = webImages.begin(); it != webImages.end(); ) {
    if (it->second.state == 0) {
      ++it;
      continue;
    }
    if (it->second.img.pBitmap) it->second.img.pBitmap->Release();
    if (it->second.img.pSource) it->second.img.pSource->Release();
    it = webImages.erase(it);
  }
  cbWeb = 0;
}


//  Images ---------------------------------------------------------------------

// Local files: relative to the document's folder, absolute, or file: URLs
std::wstring PreviewContainer::ResolvePath(const char *src)
{
  if (!src || !*src)
    return std::wstring();
  if (StartsWithI(src,"http:") || StartsWithI(src,"https:") || StartsWithI(src,"//") ||
      StartsWithI(src,"data:") || StartsWithI(src,"ftp:"))
    return std::wstring();

  std::wstring w = Utf8ToWide(src);
  WCHAR tch[MAX_PATH*2];
  if (StartsWithI(src,"file:")) {
    DWORD cch = COUNTOF(tch);
    if (FAILED(PathCreateFromUrlW(w.c_str(),tch,&cch,0)))
      return std::wstring();
    w = tch;
  }
  else {
    // An URL that may have %20 and the like, and forward slashes
    size_t q = w.find_first_of(L"?#");
    if (q != std::wstring::npos)
      w.erase(q);
    if (w.size() >= COUNTOF(tch))
      return std::wstring();
    lstrcpyn(tch,w.c_str(),COUNTOF(tch));
    UrlUnescapeW(tch,NULL,NULL,URL_UNESCAPE_INPLACE|URL_UNESCAPE_AS_UTF8);
    w = tch;
    std::replace(w.begin(),w.end(),L'/',L'\\');
  }
  if (PathIsRelativeW(w.c_str())) {
    if (!pDoc || !lstrlen(pDoc->szCurFile))
      return std::wstring();
    WCHAR tchDir[MAX_PATH];
    lstrcpyn(tchDir,pDoc->szCurFile,COUNTOF(tchDir));
    PathRemoveFileSpecW(tchDir);
    if (w[0] == L'\\') {        // root of the document's drive
      PathStripToRootW(tchDir);
      w.erase(0,1);
    }
    if (!PathCombineW(tch,tchDir,w.c_str()))
      return std::wstring();
    w = tch;
  }
  if (w.size() >= MAX_PATH || !PathCanonicalizeW(tch,w.c_str()))
    return std::wstring();
  return tch;
}

// Makes room for cb more bytes of decoded images by dropping images that the
// shown document doesn't use (any more). false if that isn't enough.
static bool MakeImageRoom(UINT64 cb)
{
  if (cbWeb + cbLocal + cb <= WEB_MAXCACHE)
    return true;
  for (auto &i : webImages) {
    PreviewImage &img = i.second.img;
    if (i.second.state == 1 && img.pSource && img.uGen != uImageGen) {
      if (img.pBitmap) img.pBitmap->Release();
      img.pSource->Release();
      img.pBitmap = NULL;
      img.pSource = NULL;
      cbWeb -= (size_t)img.cx * img.cy * 4;
      // Not downloaded again for this document, see TrimWebImages()
      img.iNote = IMG_NOTE_NOROOM;
      if (cbWeb + cbLocal + cb <= WEB_MAXCACHE)
        return true;
    }
  }
  for (auto it = pc.images.begin(); it != pc.images.end(); ) {
    PreviewImage &img = it->second;
    if (img.pSource && img.uGen != uImageGen) {
      if (img.pBitmap) img.pBitmap->Release();
      img.pSource->Release();
      cbLocal -= (size_t)img.cx * img.cy * 4;
      it = pc.images.erase(it);
      if (cbWeb + cbLocal + cb <= WEB_MAXCACHE)
        return true;
    }
    else
      ++it;
  }
  return false;
}

// Decodes the first frame now, the source may change or go away. Not if its
// decoded size is over IMG_MAXDECODED, or there's no room for it: the size is
// read before anything is converted or allocated, and img gets a note.
void PreviewContainer::Decode(IWICBitmapDecoder *pDecoder,PreviewImage &img)
{
  IWICBitmapFrameDecode *pFrame = NULL;
  IWICFormatConverter *pConv = NULL;
  UINT cx = 0, cy = 0;
  if (SUCCEEDED(pDecoder->GetFrame(0,&pFrame)) && SUCCEEDED(pFrame->GetSize(&cx,&cy))) {
    UINT64 cb = (UINT64)cx * cy * 4;
    if (cb > IMG_MAXDECODED || !MakeImageRoom(cb)) {
      img.cx = cx;
      img.cy = cy;
      img.iNote = (cb > IMG_MAXDECODED) ? IMG_NOTE_TOOLARGE : IMG_NOTE_NOROOM;
      pFrame->Release();
      return;
    }
  }
  if (pFrame &&
      SUCCEEDED(pWIC->CreateFormatConverter(&pConv)) &&
      SUCCEEDED(pConv->Initialize(pFrame,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,NULL,0.f,WICBitmapPaletteTypeMedianCut))) {
    IWICBitmap *pBitmap = NULL;
    if (SUCCEEDED(pWIC->CreateBitmapFromSource(pConv,WICBitmapCacheOnLoad,&pBitmap))) {
      img.pSource = pBitmap;
      pBitmap->GetSize(&img.cx,&img.cy);
      img.iNote = IMG_NOTE_NONE;
    }
  }
  if (pConv) pConv->Release();
  if (pFrame) pFrame->Release();
}

PreviewImage *PreviewContainer::GetImage(const char *src)
{
  std::string url = WebUrl(src);
  if (!url.empty())
    return GetWebImage(url);

  std::wstring path = ResolvePath(src);
  if (path.empty())
    return NULL;

  WIN32_FILE_ATTRIBUTE_DATA fad;
  if (!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&fad) || (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    return NULL;

  auto it = images.find(path);
  if (it != images.end()) {
    // One that had no room is tried again once per parse, there may be room now
    if (CompareFileTime(&it->second.ft,&fad.ftLastWriteTime) == 0 &&
        (it->second.iNote != IMG_NOTE_NOROOM || it->second.uGen == uImageGen)) {
      it->second.uGen = uImageGen;
      return &it->second;
    }
    if (it->second.pBitmap) it->second.pBitmap->Release();
    if (it->second.pSource) {
      it->second.pSource->Release();
      cbLocal -= (size_t)it->second.cx * it->second.cy * 4;
    }
    images.erase(it);
  }

  PreviewImage img = { NULL,NULL,0,0,fad.ftLastWriteTime };
  img.uGen = uImageGen;
  img.cbFile = ((UINT64)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
  IWICBitmapDecoder *pDecoder = NULL;
  if (img.cbFile > IMG_MAXFILE)
    img.iNote = IMG_NOTE_FILESIZE;
  else if (pWIC && SUCCEEDED(pWIC->CreateDecoderFromFilename(path.c_str(),NULL,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&pDecoder)))
    Decode(pDecoder,img);
  if (pDecoder) pDecoder->Release();
  if (img.pSource)
    cbLocal += (size_t)img.cx * img.cy * 4;
  return &(images[path] = img);
}

void PreviewContainer::load_image(const char *src,const char *,bool)
{
  GetImage(src);
}

void PreviewContainer::get_image_size(const char *src,const char *,litehtml::size &sz)
{
  PreviewImage *pImg = GetImage(src);
  sz.width = (pImg && pImg->pSource) ? (float)pImg->cx : 0;
  sz.height = (pImg && pImg->pSource) ? (float)pImg->cy : 0;
}

void PreviewContainer::draw_image(litehtml::uint_ptr,const litehtml::background_layer &layer,const std::string &url,const std::string &)
{
  PreviewImage *pImg = GetImage(url.c_str());
  if (!pImg || !pImg->pSource)
    return;
  if (!pImg->pBitmap && FAILED(pRT->CreateBitmapFromWicBitmap(pImg->pSource,NULL,&pImg->pBitmap)))
    return;
  const litehtml::position &o = layer.origin_box;
  pRT->PushAxisAlignedClip(D2D1::RectF(layer.clip_box.left(),layer.clip_box.top(),layer.clip_box.right(),layer.clip_box.bottom()),D2D1_ANTIALIAS_MODE_ALIASED);
  pRT->DrawBitmap(pImg->pBitmap,D2D1::RectF(o.left(),o.top(),o.right(),o.bottom()),1.f,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
  pRT->PopAxisAlignedClip();
}


//  Elements -------------------------------------------------------------------

// Why an image is not shown, in place of the image
static std::string ImageNote(const PreviewImage &img)
{
  char sz[160];
  double mb = (img.iNote == IMG_NOTE_FILESIZE) ? img.cbFile / 1048576.0 : (double)img.cx * img.cy * 4 / 1048576.0;
  if (img.iNote == IMG_NOTE_FILESIZE)
    sprintf_s(sz,"Image file too large to show (%.0f MB)",mb);
  else if (img.iNote == IMG_NOTE_TOOLARGE)
    sprintf_s(sz,"Image too large to show (%u\xC3\x97%u, %.0f MB)",img.cx,img.cy,mb);
  else
    sprintf_s(sz,"Image not shown, no memory left for images (%u\xC3\x97%u, %.0f MB)",img.cx,img.cy,mb);
  return sz;
}

// An image that is not shown: its alt text instead
class PreviewAltText : public litehtml::html_tag
{
public:
  explicit PreviewAltText(const litehtml::document::ptr &doc) : litehtml::html_tag(doc) {}
  void set_tagName(const char *) override { litehtml::html_tag::set_tagName("span"); }
};

litehtml::element::ptr PreviewContainer::create_element(const char *tag_name,const litehtml::string_map &attributes,const std::shared_ptr<litehtml::document> &d)
{
  if (_stricmp(tag_name,"img") != 0)
    return nullptr;
  auto src = attributes.find("src");
  if (src != attributes.end()) {
    PreviewImage *pImg = GetImage(src->second.c_str());
    if (pImg && pImg->pSource)
      return nullptr;
  }
  auto alt = attributes.find("alt");
  auto el = std::make_shared<PreviewAltText>(d);
  el->set_attr("class","img-alt");
  std::string text;
  if (src != attributes.end()) {
    PreviewImage *pImg = GetImage(src->second.c_str());
    if (pImg && pImg->iNote != IMG_NOTE_NONE) {
      text = ImageNote(*pImg);
      cImageNotes++;
    }
  }
  if (alt != attributes.end() && !alt->second.empty())
    text = text.empty() ? alt->second : text + ": " + alt->second;
  if (!text.empty())
    el->appendChild(std::make_shared<litehtml::el_text>(text.c_str(),d));
  return el;
}

void PreviewContainer::get_viewport(litehtml::position &viewport) const
{
  viewport = litehtml::position(0,0,cssWidth,cssHeight);
}

void PreviewContainer::get_media_features(litehtml::media_features &media) const
{
  media.type = litehtml::media_type_screen;
  media.width = cssWidth;
  media.height = cssHeight;
  media.device_width = (float)GetSystemMetrics(SM_CXSCREEN);
  media.device_height = (float)GetSystemMetrics(SM_CYSCREEN);
  media.color = 8;
  media.color_index = 0;
  media.monochrome = 0;
  media.resolution = 96;
}


//=============================================================================
//
//  The preview window
//
static const DOCUMENT *pShown = NULL;  // the tab whose text pc.doc holds
static BOOL  bDirty = FALSE;           // the text of pShown changed since
static BOOL  bRenderPosted = FALSE;
static int   iScroll = 0;              // device pixels
static float fScale = 1.f;             // device pixels per CSS pixel
static int   cxLayout = -1;            // client width of the last layout
static RECT  rcArea;                   // the editor area from MsgSize
static BOOL  bDragging = FALSE;
static BOOL  bOverDivider = FALSE;
static BOOL  bTracking = FALSE;
static DWORD dwLastRender = 0;         // ms
static int   cRenders = 0;
static std::map<const DOCUMENT*,int> mapScroll;   // scroll position of the other tabs
static std::shared_ptr<litehtml::render_item> riHtml, riBody, riArticle;
static std::vector<std::shared_ptr<litehtml::render_item>> vBlocks;   // see DrawDoc()
static BOOL bFastDraw = FALSE;
static litehtml::element::ptr elPressed;   // link under the mouse at WM_LBUTTONDOWN

static int ModeOf(const DOCUMENT *pDoc)
{
  return (pDoc && Preview_IsAvailable(pDoc)) ? pDoc->iPreviewMode : PREVIEW_SOURCE;
}

static int GetDpi()
{
  HDC hdc = GetDC(NULL);
  int dpi = GetDeviceCaps(hdc,LOGPIXELSY);
  ReleaseDC(NULL,hdc);
  return dpi ? dpi : 96;
}

static int DividerWidth()
{
  return (ModeOf(pCurDoc) == PREVIEW_SPLIT) ? MulDiv(5,GetDpi(),96) : 0;
}

static float CurrentScale()
{
  return GetDpi() / 96.f * iPreviewZoom / 100.f;
}

// The bar for web images that are not shown, at the top of the preview
static int BarHeight()
{
  return (!vBlocked.empty() && pShown && !setBarHidden.count(pShown)) ? MulDiv(30,GetDpi(),96) : 0;
}

// Height of the part that shows the document
static int ViewHeight()
{
  RECT rc;
  GetClientRect(hwndPreview,&rc);
  return std::max((int)rc.bottom - BarHeight(),0);
}

static std::wstring BarText()
{
  if (vBlocked.empty())
    return std::wstring();
  std::wstring w = L"Web images from " + Utf8ToWide(vBlocked[0].c_str());
  if (vBlocked.size() == 2)
    w += L" and 1 other site";
  else if (vBlocked.size() > 2)
    w += L" and " + std::to_wstring(vBlocked.size() - 1) + L" other sites";
  w += L" are not shown. Click here to allow them.";
  return w;
}

static void BarMenu(HWND hwnd)
{
  HMENU hmenu = CreatePopupMenu();
  size_t c = std::min(vBlocked.size(),(size_t)PV_MAXSITES);
  for (size_t i = 0; i < c; i++)
    AppendMenuW(hmenu,MF_STRING,IDM_PV_ALLOW + i,(L"Always show images from " + Utf8ToWide(vBlocked[i].c_str())).c_str());
  if (c > 1)
    AppendMenuW(hmenu,MF_STRING,IDM_PV_ALLOWALL,L"Always show images from all of these sites");
  AppendMenuW(hmenu,MF_SEPARATOR,0,NULL);
  AppendMenuW(hmenu,MF_STRING,IDM_PV_HIDE,L"Hide this message for this tab");
  POINT pt;
  GetCursorPos(&pt);
  POINT ptBar = { 0,BarHeight() };
  ClientToScreen(hwnd,&ptBar);
  int id = (int)TrackPopupMenu(hmenu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_LEFTALIGN|TPM_TOPALIGN,pt.x,ptBar.y,0,hwnd,NULL);
  DestroyMenu(hmenu);
  if (id)
    SendMessage(hwnd,WM_COMMAND,id,0);
}

static void SetProps()
{
  SetProp(hwndPreview,PROP_RENDERS,(HANDLE)(INT_PTR)cRenders);
  SetProp(hwndPreview,PROP_MS,(HANDLE)(INT_PTR)dwLastRender);
  SetProp(hwndPreview,PROP_HEIGHT,(HANDLE)(INT_PTR)(pc.doc ? (int)(pc.doc->height() * fScale) : 0));
  SetProp(hwndPreview,PROP_SCROLL,(HANDLE)(INT_PTR)iScroll);
  SetProp(hwndPreview,PROP_BLOCKED,(HANDLE)(INT_PTR)vBlocked.size());
  SetProp(hwndPreview,PROP_BAR,(HANDLE)(INT_PTR)BarHeight());
  SetProp(hwndPreview,PROP_WEBIMGS,(HANDLE)(INT_PTR)cWebLoaded);
  SetProp(hwndPreview,PROP_IMGKB,(HANDLE)(INT_PTR)((cbWeb + cbLocal) / 1024));
  SetProp(hwndPreview,PROP_IMGNOTES,(HANDLE)(INT_PTR)cImageNotes);
}

static int ContentHeight()
{
  return pc.doc ? (int)ceilf(pc.doc->height() * fScale) : 0;
}

static void UpdateScrollbar()
{
  int cy = ViewHeight();
  int h = ContentHeight();
  iScroll = std::max(std::min(iScroll,h - cy),0);
  SCROLLINFO si = { sizeof(si) };
  si.fMask = SIF_ALL | SIF_DISABLENOSCROLL;
  si.nMin = 0;
  si.nMax = std::max(h - 1,0);
  si.nPage = cy;
  si.nPos = iScroll;
  SetScrollInfo(hwndPreview,SB_VERT,&si,TRUE);
  SetProps();
}

static void ScrollTo(int y)
{
  y = std::max(std::min(y,ContentHeight() - ViewHeight()),0);
  if (y != iScroll) {
    iScroll = y;
    SetScrollPos(hwndPreview,SB_VERT,iScroll,TRUE);
    InvalidateRect(hwndPreview,NULL,FALSE);
    SetProps();
  }
}

static void PrepareFastDraw();
static void SelInvalidateRuns();
static void SelReset();
static void SelEnsureRuns();
static BOOL SelHasText();
static void PaintSelection(float yOffset,float cssH);

// Lays the parsed document out for the current width and zoom
static void Relayout()
{
  RECT rc;
  GetClientRect(hwndPreview,&rc);
  float fOld = fScale;
  fScale = CurrentScale();
  if (fOld != fScale)
    iScroll = (int)(iScroll * fScale / fOld);
  pc.cssWidth = std::max((rc.right - DividerWidth()) / fScale,1.f);
  pc.cssHeight = std::max(ViewHeight() / fScale,1.f);
  cxLayout = rc.right;
  if (pc.doc) {
    pc.doc->media_changed();
    pc.doc->render(pc.cssWidth);
  }
  SelInvalidateRuns();
  // The text is the same, only the boxes moved: a selection keeps its range
  // and its highlight
  if (SelHasText())
    SelEnsureRuns();
  PrepareFastDraw();
  UpdateScrollbar();
  InvalidateRect(hwndPreview,NULL,FALSE);
}

static void md_output(const MD_CHAR *text,MD_SIZE size,void *userdata)
{
  ((std::string*)userdata)->append(text,size);
}

// The text of the tab as UTF-8
static std::string GetDocText(const DOCUMENT *pDoc)
{
  HWND hwnd = pDoc->hwndEdit;
  int cb = (int)SendMessage(hwnd,SCI_GETLENGTH,0,0);
  std::string s(cb + 1,'\0');
  SendMessage(hwnd,SCI_GETTEXT,cb + 1,(LPARAM)&s[0]);
  s.resize(cb);
  UINT cp = (UINT)SendMessage(hwnd,SCI_GETCODEPAGE,0,0);
  if (cp != SC_CP_UTF8 && cb > 0) {
    int cch = MultiByteToWideChar(cp ? cp : CP_ACP,0,s.data(),cb,NULL,0);
    std::wstring w(cch,L'\0');
    MultiByteToWideChar(cp ? cp : CP_ACP,0,s.data(),cb,&w[0],cch);
    s = WideToUtf8(w.data(),cch);
  }
  return s;
}

// The user's style sheet, beside the settings file
static std::string GetUserCss()
{
  WCHAR tch[MAX_PATH];
  if (!lstrlen(szIniFile))
    return std::string();
  lstrcpyn(tch,szIniFile,COUNTOF(tch));
  PathRemoveFileSpecW(tch);
  if (!PathAppendW(tch,L"Notepad3.css"))
    return std::string();
  HANDLE hFile = CreateFileW(tch,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE)
    return std::string();
  std::string s;
  DWORD cb = GetFileSize(hFile,NULL);
  if (cb != INVALID_FILE_SIZE && cb < 4*1024*1024) {
    s.resize(cb);
    DWORD cbRead = 0;
    if (!ReadFile(hFile,&s[0],cb,&cbRead,NULL))
      cbRead = 0;
    s.resize(cbRead);
    if (s.size() >= 3 && (BYTE)s[0] == 0xEF && (BYTE)s[1] == 0xBB && (BYTE)s[2] == 0xBF)
      s.erase(0,3);
  }
  CloseHandle(hFile);
  return s;
}

// Parses the text of the active tab again and lays it out
static void Render()
{
  bRenderPosted = FALSE;
  if (!hwndPreview || ModeOf(pCurDoc) == PREVIEW_SOURCE || !pc.Init())
    return;
  KillTimer(hwndPreview,IDT_PREVIEW_TEXT);

  LARGE_INTEGER t0, t1, f;
  QueryPerformanceCounter(&t0);

  if (pShown != pCurDoc) {
    if (pShown)
      mapScroll[pShown] = iScroll;
    auto it = mapScroll.find(pCurDoc);
    iScroll = (it != mapScroll.end()) ? it->second : 0;
    pc.ClearImages();
    TrimWebImages();
    LoadAllowedHosts();
  }
  pShown = pCurDoc;
  pc.pDoc = pCurDoc;
  bDirty = FALSE;

  std::string text = GetDocText(pCurDoc);
  std::string html = "<html><head></head><body><article class=\"markdown-body\">\n";
  html.reserve(text.size() * 3 / 2 + 256);
  md_html(text.data(),(MD_SIZE)text.size(),md_output,&html,MD_DIALECT_GITHUB,MD_HTML_FLAG_SKIP_UTF8_BOM);
  html += "</article></body></html>";

  std::string css = MakeCss(DarkMode_IsActive() ? palDark : palLight);
  css += "\n";
  css += GetUserCss();

  vBlocks.clear();
  riHtml = riBody = riArticle = nullptr;
  bFastDraw = FALSE;
  elPressed = nullptr;
  SelReset();
  pc.doc.reset();
  pc.cursor.clear();
  vBlocked.clear();
  uImageGen++;
  cImageNotes = 0;
  if (cWidths > 400000) {   // no font is in use now
    widthCache.clear();
    cWidths = 0;
  }
  pc.doc = litehtml::document::createFromString(html,&pc,litehtml::master_css,css);
  LARGE_INTEGER tp;
  QueryPerformanceCounter(&tp);
  Relayout();

  QueryPerformanceCounter(&t1);
  QueryPerformanceFrequency(&f);
  dwLastRender = (DWORD)((t1.QuadPart - t0.QuadPart) * 1000 / f.QuadPart);
  SetProp(hwndPreview,PROP_PARSEMS,(HANDLE)(INT_PTR)((tp.QuadPart - t0.QuadPart) * 1000 / f.QuadPart));
  cRenders++;
  SetProps();
}

static void PostRender()
{
  if (!bRenderPosted) {
    bRenderPosted = TRUE;
    PostMessage(hwndPreview,WM_PREVIEW_RENDER,0,0);
  }
}

// Delay after typing: 300 ms, longer for documents that take long to render
static UINT TypingDelay()
{
  return (UINT)std::min(std::max(300UL,dwLastRender * 2),3000UL);
}

//  litehtml walks every element on each paint and hit test. A long document
//  has thousands of top-level blocks, so only those in view are drawn. This
//  is used when the article holds only plain blocks and nothing is positioned,
//  which is what MD4C produces; anything else is drawn by litehtml itself.

static std::shared_ptr<litehtml::render_item> ChildByTag(const std::shared_ptr<litehtml::render_item> &ri,const char *tag)
{
  for (auto &c : ri->children()) {
    const char *t = c->src_el() ? c->src_el()->get_tagName() : NULL;
    if (t && _stricmp(t,tag) == 0)
      return c;
  }
  return nullptr;
}

static BOOL HasPositioned(const litehtml::element::ptr &el)
{
  if (el->is_positioned() || el->css().get_float() != litehtml::float_none)
    return TRUE;
  for (auto &c : el->children())
    if (HasPositioned(c))
      return TRUE;
  return FALSE;
}

static void PrepareFastDraw()
{
  bFastDraw = FALSE;
  vBlocks.clear();
  riHtml = riBody = riArticle = nullptr;
  if (!pc.doc || !(riHtml = pc.doc->root_render()) ||
      !(riBody = ChildByTag(riHtml,"body")) || !(riArticle = ChildByTag(riBody,"article")) ||
      riHtml->children().size() != 1 || riBody->children().size() != 1 || HasPositioned(pc.doc->root()))
    return;
  for (auto &c : riArticle->children()) {
    const litehtml::element::ptr &el = c->src_el();
    if (!el || el->is_inline() || el->css().get_overflow() > litehtml::overflow_visible)
      return;
    vBlocks.push_back(c);
  }
  bFastDraw = TRUE;
}

static void DrawDoc(litehtml::uint_ptr hdc,float x,float y,const litehtml::position *clip)
{
  if (!bFastDraw) {
    pc.doc->draw(hdc,x,y,clip);
    return;
  }
  // The backgrounds of html, body and article, then the blocks in view
  pc.doc->root()->draw(hdc,x,y,clip,riHtml);
  float bx = x + riHtml->pos().x, by = y + riHtml->pos().y;
  riBody->src_el()->draw(hdc,bx,by,clip,riBody);
  float ax = bx + riBody->pos().x, ay = by + riBody->pos().y;
  riArticle->src_el()->draw(hdc,ax,ay,clip,riArticle);
  float cx = ax + riArticle->pos().x, cy = ay + riArticle->pos().y;

  const float slop = 200;   // list markers, margins and the like outside the boxes
  float top = clip->y - cy - slop, bottom = clip->bottom() - cy + slop;
  auto first = std::lower_bound(vBlocks.begin(),vBlocks.end(),top,
    [](const std::shared_ptr<litehtml::render_item> &ri,float v) { return ri->pos().bottom() < v; });
  auto last = first;
  while (last != vBlocks.end() && (*last)->pos().y <= bottom)
    ++last;
  for (litehtml::draw_flag flag : { litehtml::draw_block,litehtml::draw_floats,litehtml::draw_inlines }) {
    for (auto it = first; it != last; ++it) {
      if (!(*it)->is_visible())
        continue;
      if (flag == litehtml::draw_block)
        (*it)->src_el()->draw(hdc,cx,cy,clip,*it);
      (*it)->draw_children(hdc,cx,cy,clip,flag,0);
    }
  }
}

static void Paint(HDC hdc)
{
  RECT rc;
  LARGE_INTEGER t0, t1, f;
  QueryPerformanceCounter(&t0);
  GetClientRect(hwndPreview,&rc);
  if (!pc.Init() || !pc.EnsureTarget() || rc.right <= 0 || rc.bottom <= 0)
    return;
  if (FAILED(pc.pRT->BindDC(hdc,&rc)))
    return;

  const Palette &pal = DarkMode_IsActive() ? palDark : palLight;
  float s = fScale;
  pc.pRT->SetDpi(96.f * s,96.f * s);
  pc.pRT->BeginDraw();
  pc.pRT->SetTransform(D2D1::Matrix3x2F::Identity());
  pc.pRT->Clear(ParseHex(pal.bg));

  int cxDivider = DividerWidth();
  if (cxDivider) {
    pc.pBrush->SetColor(ParseHex(DarkMode_IsActive() ? "#3a3a3a" : "#e1e4e8"));
    pc.pRT->FillRectangle(D2D1::RectF(0,0,cxDivider / s,rc.bottom / s),pc.pBrush);
  }

  int cyBar = (pShown == pCurDoc) ? BarHeight() : 0;
  if (pc.doc && pShown == pCurDoc) {
    float cssW = (rc.right - cxDivider) / s, cssH = (rc.bottom - cyBar) / s;
    pc.pRT->SetTransform(D2D1::Matrix3x2F::Translation(cxDivider / s,cyBar / s));
    pc.pRT->PushAxisAlignedClip(D2D1::RectF(0,0,cssW,cssH),D2D1_ANTIALIAS_MODE_ALIASED);
    litehtml::position clip(0,0,cssW,cssH);
    pc.cClips = 0;
    DrawDoc((litehtml::uint_ptr)pc.pRT,0,-iScroll / s,&clip);
    while (pc.cClips > 0)
      pc.del_clip();
    PaintSelection(-iScroll / s,cssH);
    pc.pRT->PopAxisAlignedClip();
  }

  if (cyBar) {
    // In units of 1/96 inch, whatever the zoom of the preview
    float d = GetDpi() / 96.f;
    float x0 = cxDivider / d, x1 = rc.right / d, h = cyBar / d;
    BOOL bDark = DarkMode_IsActive();
    pc.pRT->SetTransform(D2D1::Matrix3x2F::Scale(d / s,d / s));
    pc.pBrush->SetColor(ParseHex(bDark ? "#3b3421" : "#fff8c5"));
    pc.pRT->FillRectangle(D2D1::RectF(x0,0,x1,h),pc.pBrush);
    pc.pBrush->SetColor(ParseHex(bDark ? "#5c5130" : "#e6d28a"));
    pc.pRT->FillRectangle(D2D1::RectF(x0,h - 1,x1,h),pc.pBrush);
    if (!pc.pBarFormat &&
        SUCCEEDED(pc.pDW->CreateTextFormat(L"Segoe UI",NULL,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12.f,L"",&pc.pBarFormat))) {
      DWRITE_TRIMMING trim = { DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0 };
      IDWriteInlineObject *pSign = NULL;
      pc.pBarFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
      pc.pBarFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
      pc.pDW->CreateEllipsisTrimmingSign(pc.pBarFormat,&pSign);
      pc.pBarFormat->SetTrimming(&trim,pSign);
      if (pSign) pSign->Release();
    }
    if (pc.pBarFormat && x1 - x0 > 24) {
      std::wstring w = BarText();
      pc.pBrush->SetColor(ParseHex(bDark ? "#e0e0e0" : "#1f2328"));
      pc.pRT->DrawTextW(w.c_str(),(UINT32)w.size(),pc.pBarFormat,D2D1::RectF(x0 + 10,0,x1 - 10,h - 1),pc.pBrush,D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
  }

  if (pc.pRT->EndDraw() == D2DERR_RECREATE_TARGET)
    pc.ReleaseTarget();

  QueryPerformanceCounter(&t1);
  QueryPerformanceFrequency(&f);
  SetProp(hwndPreview,PROP_PAINTMS,(HANDLE)(INT_PTR)((t1.QuadPart - t0.QuadPart) * 1000 / f.QuadPart));
}

// Document coordinates (CSS pixels) of a point in the client area
static void ToDoc(int x,int y,float *px,float *py,float *pcx,float *pcy)
{
  *pcx = (x - DividerWidth()) / fScale;
  *pcy = (y - BarHeight()) / fScale;
  *px = *pcx;
  *py = *pcy + iScroll / fScale;
}

// The element under a point, in document coordinates. litehtml's own mouse
// handling walks the whole document for every mouse move, so this looks only
// at the block under the point (see DrawDoc), and the preview does the rest:
// the hand over links and following them.
static litehtml::element::ptr HitTest(float x,float y,float cx,float cy)
{
  if (!pc.doc || !pc.doc->root_render())
    return nullptr;
  if (!bFastDraw)
    return pc.doc->root_render()->get_element_by_point(x,y,cx,cy,nullptr);
  float ox = riHtml->pos().x + riBody->pos().x + riArticle->pos().x;
  float oy = riHtml->pos().y + riBody->pos().y + riArticle->pos().y;
  auto it = std::lower_bound(vBlocks.begin(),vBlocks.end(),y - oy - 100,
    [](const std::shared_ptr<litehtml::render_item> &ri,float v) { return ri->pos().bottom() < v; });
  for (; it != vBlocks.end() && (*it)->pos().y <= y - oy + 100; ++it) {
    auto el = (*it)->get_element_by_point(x - ox,y - oy,cx,cy,nullptr);
    if (el)
      return el;
  }
  return nullptr;
}

static litehtml::element::ptr LinkOf(litehtml::element::ptr el)
{
  for (; el; el = el->parent()) {
    const char *tag = el->get_tagName();
    if (tag && _stricmp(tag,"a") == 0 && el->get_attr("href"))
      return el;
  }
  return nullptr;
}

static litehtml::element::ptr LinkAt(int x,int y)
{
  float dx, dy, cx, cy;
  ToDoc(x,y,&dx,&dy,&cx,&cy);
  return LinkOf(HitTest(dx,dy,cx,cy));
}


//  Selection ------------------------------------------------------------------
//
//  litehtml lays out the text but knows nothing of selecting it. The words and
//  spaces it has placed are collected in reading order (the order of the
//  document) into one string, selText, with line breaks and tabs between
//  blocks and table cells. Each word or space that is shown is a run with its
//  place in that string and its box in document coordinates (CSS pixels).
//  A selection is a range of selText, from the anchor to the caret.
//  The runs are collected when they are first needed after a layout.

struct SelRun {
  size_t start, len;           // in selText
  float  x, y, cx, cy;         // the box, document coordinates
  PreviewFont *pf;
};

enum { SEP_NONE, SEP_SPACE, SEP_TAB, SEP_LINE, SEP_PARA };

static std::wstring selText;
static std::vector<SelRun> vRuns;
static std::vector<size_t> vPreTabs;   // places of tabs in preformatted text, ascending
static BOOL   bRunsValid = FALSE;
static size_t iSelAnchor = 0, iSelCaret = 0;
static BOOL   bSelecting = FALSE;     // the mouse button is down in the document
static BOOL   bSelDragged = FALSE;    // and it has moved far enough to select
static POINT  ptSelDown;              // where it went down, client coordinates
static POINT  ptSelLast;              // where it was last, client coordinates
static int    iSep = SEP_NONE;        // separator due before the next text
static int    cCellTabs = 0;          // tabs due between table cells, even empty ones
#define IDT_PREVIEW_AUTOSCROLL 3

static void SelAppend(const std::wstring &w)
{
  selText += w;
}

static void SelFlushSep();

// Writes the separator that is due, if there is text before it, then the
// tabs between table cells. Those are kept apart, so that empty cells
// (leading, between others, trailing) keep their place in the row.
static void SelFlush()
{
  SelFlushSep();
  selText.append(cCellTabs,L'\t');
  cCellTabs = 0;
}

static void SelFlushSep()
{
  if (iSep == SEP_NONE || selText.empty()) {
    iSep = SEP_NONE;
    return;
  }
  WCHAR chLast = selText.back();
  size_t cNewlines = 0;
  for (size_t i = selText.size(); i > 0 && selText[i - 1] == L'\n'; i--)
    cNewlines++;
  switch (iSep) {
    case SEP_SPACE:
      if (chLast != L' ' && chLast != L'\t' && chLast != L'\n')
        selText += L' ';
      break;
    case SEP_TAB:
      if (chLast != L'\n')
        selText += L'\t';
      break;
    case SEP_LINE:
      if (cNewlines < 1)
        selText += L'\n';
      break;
    case SEP_PARA:
      selText.append(cNewlines < 2 ? 2 - cNewlines : 0,L'\n');
      break;
  }
  iSep = SEP_NONE;
}

static void SelRequest(int sep)
{
  iSep = std::max(iSep,sep);
}

static void SelAddRun(const litehtml::element::ptr &el,const std::wstring &w,BOOL bPre = FALSE)
{
  SelFlush();
  if (bPre)
    for (size_t i = 0; i < w.size(); i++)
      if (w[i] == L'\t')
        vPreTabs.push_back(selText.size() + i);
  auto ri = el->get_render_item();
  auto par = el->parent();
  if (ri && ri->is_visible() && par) {
    litehtml::position pos = el->get_placement();
    SelRun r = { selText.size(),w.size(),pos.x,pos.y,pos.width,pos.height,(PreviewFont*)par->css().get_font() };
    if (r.pf && r.cx > 0 && r.cy > 0)
      vRuns.push_back(r);
  }
  SelAppend(w);
}

static BOOL IsParagraphTag(const char *tag)
{
  static const char *tags[] = { "p","h1","h2","h3","h4","h5","h6","pre","blockquote","table","hr","details" };
  if (!tag)
    return FALSE;
  for (const char *t : tags)
    if (_stricmp(tag,t) == 0)
      return TRUE;
  return FALSE;
}

static void SelWalk(const litehtml::element::ptr &el,int *pCellsInRow)
{
  if (el->is_text()) {
    std::string s;
    el->get_text(s);
    if (s.empty())
      return;
    litehtml::white_space ws = el->css().get_white_space();
    BOOL bPre = (ws == litehtml::white_space_pre || ws == litehtml::white_space_pre_wrap);
    if (el->is_break()) {               // a line break in preformatted text
      SelFlush();
      SelAppend(L"\n");
    }
    else if (el->is_space()) {
      if (bPre)
        SelAddRun(el,Utf8ToWide(s.c_str()),TRUE);
      else if (iSep == SEP_NONE && !selText.empty() &&
               selText.back() != L' ' && selText.back() != L'\n' && selText.back() != L'\t') {
        auto ri = el->get_render_item();
        if (ri && ri->is_visible())
          SelAddRun(el,L" ");
        else
          SelRequest(SEP_SPACE);
      }
    }
    else
      SelAddRun(el,Utf8ToWide(s.c_str()));
    return;
  }

  if (el->is_break()) {                 // <br>
    SelFlush();
    SelAppend(L"\n");
    return;
  }

  litehtml::style_display d = el->css().get_display();
  if (d == litehtml::display_none)
    return;
  const char *tag = el->get_tagName();
  if (tag && (_stricmp(tag,"head") == 0 || _stricmp(tag,"style") == 0 || _stricmp(tag,"script") == 0))
    return;

  int sep = SEP_NONE;
  int cCells = 0;
  switch (d) {
    case litehtml::display_table_cell:
      if (pCellsInRow && (*pCellsInRow)++ > 0)
        cCellTabs++;
      break;
    case litehtml::display_table_row:
      pCellsInRow = &cCells;
      sep = SEP_LINE;
      break;
    case litehtml::display_block:
    case litehtml::display_list_item:
    case litehtml::display_table:
    case litehtml::display_table_caption:
    case litehtml::display_table_row_group:
    case litehtml::display_table_header_group:
    case litehtml::display_table_footer_group:
    case litehtml::display_flex:
      sep = IsParagraphTag(tag) ? SEP_PARA : SEP_LINE;
      break;
    default:
      break;
  }

  SelRequest(sep);
  for (auto &child : el->children())
    SelWalk(child,pCellsInRow);
  // Tabs of empty cells at the end of the row, before its line end
  if (d == litehtml::display_table_row && cCellTabs > 0)
    SelFlush();
  SelRequest(sep);
}

static void SelInvalidateRuns()
{
  bRunsValid = FALSE;
  vRuns.clear();
  vPreTabs.clear();
}

// After a new parse; the text changes, so does the selection
static void SelReset()
{
  SelInvalidateRuns();
  selText.clear();
  iSelAnchor = iSelCaret = 0;
  bSelecting = bSelDragged = FALSE;
  if (hwndPreview)
    SetProp(hwndPreview,PROP_SELLEN,(HANDLE)0);
}

static void SelEnsureRuns()
{
  if (bRunsValid)
    return;
  bRunsValid = TRUE;
  selText.clear();
  vRuns.clear();
  vPreTabs.clear();
  iSep = SEP_NONE;
  cCellTabs = 0;
  if (pc.doc && pc.doc->root())
    SelWalk(pc.doc->root(),NULL);
  iSep = SEP_NONE;
  cCellTabs = 0;
  iSelAnchor = std::min(iSelAnchor,selText.size());
  iSelCaret = std::min(iSelCaret,selText.size());
}

static BOOL SelHasText()
{
  return iSelAnchor != iSelCaret;
}

static IDWriteTextLayout *RunLayout(const SelRun &r)
{
  IDWriteTextLayout *pLayout = NULL;
  if (FAILED(pc.pDW->CreateTextLayout(selText.c_str() + r.start,(UINT32)r.len,r.pf->pFormat,100000.f,r.pf->height,&pLayout)))
    return NULL;
  return pLayout;
}

// Horizontal position of a character of a run, from the run's left edge
static float RunCharX(const SelRun &r,size_t i)
{
  if (i == 0)
    return 0;
  if (i >= r.len)
    return r.cx;
  float x = 0, y = 0;
  DWRITE_HIT_TEST_METRICS m;
  IDWriteTextLayout *pLayout = RunLayout(r);
  if (pLayout) {
    pLayout->HitTestTextPosition((UINT32)i,FALSE,&x,&y,&m);
    pLayout->Release();
  }
  return std::min(x,r.cx);
}

// The run nearest to a point: on its line first, then across
static const SelRun *RunNear(float x,float y,BOOL *pbInside)
{
  const SelRun *pBest = NULL;
  float dyBest = 0, dxBest = 0;
  for (const SelRun &r : vRuns) {
    float dy = (y < r.y) ? r.y - y : (y > r.y + r.cy) ? y - (r.y + r.cy) : 0;
    float dx = (x < r.x) ? r.x - x : (x > r.x + r.cx) ? x - (r.x + r.cx) : 0;
    if (!pBest || dy < dyBest || (dy == dyBest && dx < dxBest)) {
      pBest = &r;
      dyBest = dy;
      dxBest = dx;
      if (dy == 0 && dx == 0)
        break;
    }
  }
  if (pbInside)
    *pbInside = (pBest && dyBest == 0 && dxBest == 0);
  return pBest;
}

// The place in selText for a point in document coordinates
static size_t OffsetAt(float x,float y)
{
  SelEnsureRuns();
  const SelRun *r = RunNear(x,y,NULL);
  if (!r)
    return selText.size();
  if (x <= r->x)
    return r->start;
  if (x >= r->x + r->cx)
    return r->start + r->len;
  size_t i = r->len;
  IDWriteTextLayout *pLayout = RunLayout(*r);
  if (pLayout) {
    BOOL bTrailing = FALSE, bInside = FALSE;
    DWRITE_HIT_TEST_METRICS m;
    if (SUCCEEDED(pLayout->HitTestPoint(x - r->x,r->pf->height / 2,&bTrailing,&bInside,&m)))
      i = m.textPosition + (bTrailing ? m.length : 0);
    pLayout->Release();
  }
  return r->start + std::min(i,r->len);
}

static size_t OffsetAtClient(int x,int y)
{
  float dx, dy, cx, cy;
  ToDoc(x,y,&dx,&dy,&cx,&cy);
  return OffsetAt(dx,dy);
}

// Draws the selection over the document, with the transform of the document
static void PaintSelection(float yOffset,float cssH)
{
  int cBoxes = 0;
  SetProp(hwndPreview,PROP_SELPAINT,(HANDLE)0);
  if (!SelHasText() || !bRunsValid)
    return;
  size_t s0 = std::min(iSelAnchor,iSelCaret), s1 = std::max(iSelAnchor,iSelCaret);
  float top = -yOffset, bottom = top + cssH;
  pc.pBrush->SetColor(DarkMode_IsActive() ? D2D1::ColorF(0x3d8bfd,0.40f) : D2D1::ColorF(0x0969da,0.25f));
  for (const SelRun &r : vRuns) {
    if (r.start + r.len <= s0 || r.start >= s1)
      continue;
    if (r.y + r.cy < top || r.y > bottom)
      continue;
    float x0 = r.x, x1 = r.x + r.cx;
    if (s0 > r.start)
      x0 = r.x + RunCharX(r,s0 - r.start);
    if (s1 < r.start + r.len)
      x1 = r.x + RunCharX(r,s1 - r.start);
    if (x1 > x0) {
      pc.pRT->FillRectangle(D2D1::RectF(x0,r.y + yOffset,x1,r.y + r.cy + yOffset),pc.pBrush);
      cBoxes++;
    }
  }
  SetProp(hwndPreview,PROP_SELPAINT,(HANDLE)(INT_PTR)cBoxes);
}

static void SelSet(size_t anchor,size_t caret)
{
  if (anchor != iSelAnchor || caret != iSelCaret) {
    iSelAnchor = anchor;
    iSelCaret = caret;
    InvalidateRect(hwndPreview,NULL,FALSE);
  }
  SetProp(hwndPreview,PROP_SELLEN,(HANDLE)(INT_PTR)(std::max(iSelAnchor,iSelCaret) - std::min(iSelAnchor,iSelCaret)));
}

// The word (or the space) at a place
static void SelWordAt(size_t i)
{
  for (const SelRun &r : vRuns)
    if (i >= r.start && i < r.start + r.len) {
      SelSet(r.start,r.start + r.len);
      return;
    }
  SelSet(i,i);
}

// Is a place in selText inside preformatted text (a run of a <pre>)?
static BOOL IsPreAt(size_t i)
{
  return std::binary_search(vPreTabs.begin(),vPreTabs.end(),i);
}

// The selected text, ready for the clipboard: Windows line ends and no
// spaces at the ends of lines
static std::wstring SelGetText()
{
  size_t s0 = std::min(iSelAnchor,iSelCaret), s1 = std::max(iSelAnchor,iSelCaret);
  std::wstring w, out;
  if (s1 <= selText.size())
    w = selText.substr(s0,s1 - s0);
  out.reserve(w.size() + w.size() / 16);
  for (size_t i = 0; i < w.size(); i++) {
    if (w[i] == L'\n' || (w[i] == L'\t' && !IsPreAt(s0 + i))) {
      while (!out.empty() && out.back() == L' ')
        out.pop_back();
      out += (w[i] == L'\n') ? L"\r\n" : L"\t";
    }
    else
      out += w[i];
  }
  return out;
}

static BOOL SelCopy()
{
  if (!SelHasText())
    return FALSE;
  std::wstring w = SelGetText();
  if (!OpenClipboard(hwndPreview))
    return FALSE;
  EmptyClipboard();
  HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE,(w.size() + 1) * sizeof(WCHAR));
  if (h) {
    WCHAR *p = (WCHAR*)GlobalLock(h);
    memcpy(p,w.c_str(),(w.size() + 1) * sizeof(WCHAR));
    GlobalUnlock(h);
    if (!SetClipboardData(CF_UNICODETEXT,h))
      GlobalFree(h);
  }
  CloseClipboard();
  return TRUE;
}

static void SelAll()
{
  SelEnsureRuns();
  SelSet(0,selText.size());
}

// Selecting with the mouse at a point, in client coordinates. Outside the
// view, this scrolls towards it; a timer repeats it while the mouse is there.
static void SelAutoScroll(POINT pt)
{
  int top = BarHeight(), bottom = top + ViewHeight();
  int step = 0;
  if (pt.y < top)
    step = -std::max((int)(top - pt.y) / 2,(int)(8 * fScale));
  else if (pt.y >= bottom)
    step = std::max((int)(pt.y - bottom) / 2,(int)(8 * fScale));
  if (step)
    ScrollTo(iScroll + step);
  int y = std::max(std::min((int)pt.y,bottom - 1),top);
  SelSet(iSelAnchor,OffsetAtClient(pt.x,y));
}


// GitHub's anchors for headings
static std::string Slug(const std::string &text)
{
  std::wstring w = Utf8ToWide(text.c_str()), o;
  for (WCHAR ch : w) {
    if (ch == L' ')
      o += L'-';
    else if (ch == L'-' || ch == L'_' || IsCharAlphaNumericW(ch)) {
      WCHAR c[2] = { ch,0 };
      CharLowerW(c);
      o += c[0];
    }
  }
  return WideToUtf8(o.c_str());
}

static litehtml::element::ptr FindAnchor(const litehtml::element::ptr &el,const std::string &name,std::map<std::string,int> &slugs)
{
  const char *tag = el->get_tagName();
  const char *id = el->get_attr("id");
  const char *nm = el->get_attr("name");
  if ((id && name == id) || (nm && name == nm))
    return el;
  if (tag && (tag[0] == 'h' || tag[0] == 'H') && tag[1] >= '1' && tag[1] <= '6' && !tag[2]) {
    std::string text;
    el->get_text(text);
    std::string slug = Slug(text);
    int n = slugs[slug]++;
    if (n)
      slug += "-" + std::to_string(n);
    if (slug == name)
      return el;
  }
  for (auto &child : el->children()) {
    auto found = FindAnchor(child,name,slugs);
    if (found)
      return found;
  }
  return nullptr;
}

// Scrolls to a heading or anchor, given as in the link, without the #
static void ScrollToAnchor(const std::string &anchor)
{
  if (anchor.empty() || !pc.doc)
    return;
  WCHAR tch[1024];
  lstrcpyn(tch,Utf8ToWide(anchor.c_str()).c_str(),COUNTOF(tch));
  UrlUnescapeW(tch,NULL,NULL,URL_UNESCAPE_INPLACE|URL_UNESCAPE_AS_UTF8);
  std::map<std::string,int> slugs;
  auto el = FindAnchor(pc.doc->root(),WideToUtf8(tch),slugs);
  if (el)
    ScrollTo((int)(el->get_placement().y * fScale));
}

// A link to a local file, clicked in the preview: opened after the click is
// handled, since switching tabs replaces the document the link is part of
static std::wstring linkFile;
static std::string  linkAnchor;

// Always opened as text in a tab, never run
static void OpenLinkedFile()
{
  std::wstring file;
  std::string anchor;
  file.swap(linkFile);
  anchor.swap(linkAnchor);
  if (file.empty() || !IsWindowEnabled(hwndMain))
    return;

  if (PathIsDirectoryW(file.c_str())) {
    OpenFilesDlg(hwndMain,file.c_str());
    return;
  }
  if (!PathFileExistsW(file.c_str())) {
    MsgBox(MBWARN,IDS_ERR_LOADFILE,file.c_str());
    return;
  }

  int mode = ModeOf(pCurDoc);
  BOOL bOpened = FileLoad(FALSE,FALSE,FALSE,FALSE,file.c_str());
  if (!bOpened)
    return;
  // A new tab is shown like the one with the link, if it is Markdown. A tab
  // that was already open keeps its mode.
  if (bOpened != FILELOAD_ALREADYOPEN)
    Preview_SetMode(mode);
  if (!anchor.empty() && ModeOf(pCurDoc) != PREVIEW_SOURCE) {
    if (pShown != pCurDoc || bDirty || !pc.doc)
      Render();
    ScrollToAnchor(anchor);
  }
}

// mailto:, vscode: and the like, but not C:
static bool HasScheme(const char *url)
{
  size_t n = strcspn(url,":/\\?#");
  return url[n] == ':' && n > 1;
}

void PreviewContainer::on_anchor_click(const char *url,const litehtml::element::ptr &)
{
  if (!url)
    return;
  if (StartsWithI(url,"http://") || StartsWithI(url,"https://") || StartsWithI(url,"mailto:")) {
    std::wstring w = Utf8ToWide(url);
    ShellExecuteW(hwndMain,L"open",w.c_str(),NULL,NULL,SW_SHOWNORMAL);
  }
  else if (url[0] == '#')
    ScrollToAnchor(url + 1);
  else if (!HasScheme(url) || StartsWithI(url,"file:")) {
    std::string path = url;
    size_t hash = path.find('#');
    linkAnchor = (hash != std::string::npos) ? path.substr(hash + 1) : std::string();
    if (hash != std::string::npos)
      path.erase(hash);
    linkFile = ResolvePath(path.c_str());
    if (!linkFile.empty())
      PostMessage(hwndPreview,WM_PREVIEW_OPENLINK,0,0);
  }
}

static BOOL OverDivider(int x)
{
  return x >= 0 && x < DividerWidth();
}

static LRESULT CALLBACK Preview_WndProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch (umsg)
  {
    case WM_ERASEBKGND:
      return 1;

    // Commands that change the source are disabled while the preview has
    // the focus: the toolbar shows that
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
      PostMessage(hwndMain,WM_PREVIEWFOCUS,0,0);
      break;

    case WM_PAINT:
      {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd,&ps);
        Paint(hdc);
        EndPaint(hwnd,&ps);
      }
      return 0;

    case WM_PRINTCLIENT:
      Paint((HDC)wParam);
      return 0;

    case WM_SIZE:
      if (pc.doc && LOWORD(lParam) != cxLayout)
        Relayout();
      else
        UpdateScrollbar();
      InvalidateRect(hwnd,NULL,FALSE);
      return 0;

    case WM_VSCROLL:
      {
        SCROLLINFO si = { sizeof(si),SIF_ALL };
        GetScrollInfo(hwnd,SB_VERT,&si);
        int y = iScroll, line = (int)(40 * fScale);
        switch (LOWORD(wParam)) {
          case SB_LINEUP:        y -= line; break;
          case SB_LINEDOWN:      y += line; break;
          case SB_PAGEUP:        y -= (int)si.nPage; break;
          case SB_PAGEDOWN:      y += (int)si.nPage; break;
          case SB_TOP:           y = 0; break;
          case SB_BOTTOM:        y = si.nMax; break;
          case SB_THUMBTRACK:
          case SB_THUMBPOSITION: y = si.nTrackPos; break;
        }
        ScrollTo(y);
      }
      return 0;

    case WM_MOUSEWHEEL:
      if (GET_KEYSTATE_WPARAM(wParam) & MK_CONTROL) {
        int i = iPreviewZoom + ((GET_WHEEL_DELTA_WPARAM(wParam) > 0) ? 10 : -10);
        i = std::max(std::min(i,300),50);
        if (i != iPreviewZoom) {
          iPreviewZoom = i;
          Relayout();
        }
      }
      else {
        UINT uLines = 3;
        SystemParametersInfo(SPI_GETWHEELSCROLLLINES,0,&uLines,0);
        if (uLines == WHEEL_PAGESCROLL) {
          RECT rc;
          GetClientRect(hwnd,&rc);
          ScrollTo(iScroll - GET_WHEEL_DELTA_WPARAM(wParam) * rc.bottom / WHEEL_DELTA);
        }
        else
          ScrollTo(iScroll - (int)(GET_WHEEL_DELTA_WPARAM(wParam) * (int)uLines * 20 * fScale / WHEEL_DELTA));
      }
      return 0;

    case WM_KEYDOWN:
      {
        RECT rc;
        GetClientRect(hwnd,&rc);
        int line = (int)(40 * fScale), page = std::max(ViewHeight() - line,line);
        switch (wParam) {
          case VK_UP:    ScrollTo(iScroll - line); return 0;
          case VK_DOWN:  ScrollTo(iScroll + line); return 0;
          case VK_PRIOR: ScrollTo(iScroll - page); return 0;
          case VK_NEXT:  ScrollTo(iScroll + page); return 0;
          case VK_HOME:  ScrollTo(0); return 0;
          case VK_END:   ScrollTo(ContentHeight()); return 0;
          case VK_INSERT:
            if (GetKeyState(VK_CONTROL) < 0) {
              SelCopy();
              return 0;
            }
            break;
        }
      }
      break;

    case WM_SETCURSOR:
      if (LOWORD(lParam) == HTCLIENT) {
        if (bOverDivider || bDragging)
          SetCursor(LoadCursor(NULL,IDC_SIZEWE));
        else if (pc.cursor == "pointer")
          SetCursor(LoadCursor(NULL,IDC_HAND));
        else if (pc.cursor == "text")
          SetCursor(LoadCursor(NULL,IDC_IBEAM));
        else
          SetCursor(LoadCursor(NULL,IDC_ARROW));
        return TRUE;
      }
      break;

    case WM_MOUSEMOVE:
      {
        int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
        if (!bTracking) {
          TRACKMOUSEEVENT tme = { sizeof(tme),TME_LEAVE,hwnd,0 };
          bTracking = TrackMouseEvent(&tme);
        }
        if (bDragging) {
          POINT pt = { x,y };
          MapWindowPoints(hwnd,hwndMain,&pt,1);
          int cx = rcArea.right - rcArea.left;
          if (cx > 0) {
            int i = MulDiv(pt.x - rcArea.left,100,cx);
            i = std::max(std::min(i,90),10);
            if (i != iPreviewSplit) {
              iPreviewSplit = i;
              PostMessage(hwnd,WM_PREVIEW_UPDATE,0,0);
            }
          }
          return 0;
        }
        if (bSelecting) {
          // Windows also sends a move when the capture is set, with the
          // button state as it is: only a move with the button down drags
          if (!(wParam & MK_LBUTTON))
            return 0;
          if (!bSelDragged && (abs(x - ptSelDown.x) > GetSystemMetrics(SM_CXDRAG) ||
                               abs(y - ptSelDown.y) > GetSystemMetrics(SM_CYDRAG))) {
            bSelDragged = TRUE;
            elPressed = nullptr;
            SetTimer(hwnd,IDT_PREVIEW_AUTOSCROLL,50,NULL);
          }
          ptSelLast.x = x;
          ptSelLast.y = y;
          if (bSelDragged) {
            pc.cursor = "text";
            SelAutoScroll(ptSelLast);
          }
          return 0;
        }
        bOverDivider = OverDivider(x);
        if (!bOverDivider && y < BarHeight())
          pc.cursor = "pointer";
        else if (bOverDivider)
          pc.cursor = "";
        else if (LinkAt(x,y))
          pc.cursor = "pointer";
        else    // not only over words: finding them would mean collecting them all
          pc.cursor = (pc.doc && pShown == pCurDoc) ? "text" : "";
      }
      return 0;

    case WM_MOUSELEAVE:
      bTracking = FALSE;
      bOverDivider = FALSE;
      pc.cursor.clear();
      return 0;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      {
        int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
        if (ModeOf(pCurDoc) == PREVIEW_RENDERED)
          SetFocus(hwnd);
        if (OverDivider(x)) {
          bDragging = TRUE;
          SetCapture(hwnd);
          return 0;
        }
        if (y < BarHeight()) {
          BarMenu(hwnd);
          return 0;
        }
        if (!pc.doc || pShown != pCurDoc)
          return 0;
        // Selecting text takes the focus from the editor, for Ctrl+C
        SetFocus(hwnd);
        size_t i = OffsetAtClient(x,y);
        if (umsg == WM_LBUTTONDBLCLK) {
          elPressed = nullptr;
          SelWordAt(i);
          return 0;
        }
        BOOL bShift = (wParam & MK_SHIFT) != 0;
        elPressed = bShift ? nullptr : LinkAt(x,y);
        SelSet(bShift ? iSelAnchor : i,i);
        bSelecting = TRUE;
        bSelDragged = bShift;
        ptSelDown.x = ptSelLast.x = x;
        ptSelDown.y = ptSelLast.y = y;
        SetCapture(hwnd);
      }
      return 0;

    case WM_LBUTTONUP:
      if (bDragging) {
        bDragging = FALSE;
        ReleaseCapture();
        return 0;
      }
      if (bSelecting) {
        bSelecting = FALSE;
        KillTimer(hwnd,IDT_PREVIEW_AUTOSCROLL);
        if (GetCapture() == hwnd)
          ReleaseCapture();
      }
      if (elPressed) {
        litehtml::element::ptr el = LinkAt(GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam));
        litehtml::element::ptr elOld = elPressed;
        elPressed = nullptr;
        if (el == elOld)
          pc.on_anchor_click(el->get_attr("href"),el);
      }
      return 0;

    case WM_CAPTURECHANGED:
      bDragging = FALSE;
      bSelecting = FALSE;
      KillTimer(hwnd,IDT_PREVIEW_AUTOSCROLL);
      return 0;

    case WM_TIMER:
      if (wParam == IDT_PREVIEW_TEXT) {
        KillTimer(hwnd,IDT_PREVIEW_TEXT);
        if (bDirty && pShown == pCurDoc)
          Render();
      }
      else if (wParam == IDT_PREVIEW_AUTOSCROLL) {
        if (bSelecting && bSelDragged)
          SelAutoScroll(ptSelLast);
        else
          KillTimer(hwnd,IDT_PREVIEW_AUTOSCROLL);
      }
      else if (wParam == IDT_PREVIEW_IMAGES) {
        KillTimer(hwnd,IDT_PREVIEW_IMAGES);
        if (pShown == pCurDoc && ModeOf(pCurDoc) != PREVIEW_SOURCE)
          Render();
      }
      return 0;

    case WM_PREVIEW_IMAGE:
      // Several images may arrive together: parse again once, shortly
      if (WebImageArrived((WebJob*)lParam))
        SetTimer(hwnd,IDT_PREVIEW_IMAGES,150,NULL);
      SetProps();
      return 0;

    case WM_COMMAND:
      {
        UINT id = LOWORD(wParam);
        if (id >= IDM_PV_ALLOW && id < IDM_PV_ALLOW + PV_MAXSITES) {
          if (id - IDM_PV_ALLOW >= vBlocked.size())
            return 0;
          AllowHost(std::string(vBlocked[id - IDM_PV_ALLOW]));
        }
        else if (id == IDM_PV_ALLOWALL) {
          std::vector<std::string> v = vBlocked;
          for (const std::string &h : v)
            AllowHost(h);
        }
        else if (id == IDM_PV_HIDE) {
          if (pShown) {
            setBarHidden.insert(pShown);
            Relayout();
          }
          return 0;
        }
        else
          break;
        if (pShown == pCurDoc && ModeOf(pCurDoc) != PREVIEW_SOURCE)
          Render();
      }
      return 0;

    case WM_PREVIEW_RENDER:
      Render();
      return 0;

    case WM_PREVIEW_UPDATE:
      Preview_DocSwitched();
      return 0;

    case WM_PREVIEW_OPENLINK:
      OpenLinkedFile();
      return 0;

    case WM_CONTEXTMENU:
      {
        POINT pt = { GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam) };
        if (pt.x == -1 && pt.y == -1) {        // from the keyboard
          pt.x = DividerWidth();
          pt.y = BarHeight();
          ClientToScreen(hwnd,&pt);
        }
        else {
          POINT ptc = pt;
          ScreenToClient(hwnd,&ptc);
          if (OverDivider(ptc.x) || ptc.y < BarHeight())
            return 0;
        }
        if (!pc.doc || pShown != pCurDoc)
          return 0;
        SetFocus(hwnd);
        HMENU hmenu = CreatePopupMenu();
        AppendMenuW(hmenu,MF_STRING | (SelHasText() ? 0 : MF_GRAYED),IDM_EDIT_COPY,L"&Copy\tCtrl+C");
        AppendMenuW(hmenu,MF_STRING,IDM_EDIT_SELECTALL,L"Select &All\tCtrl+A");
        UINT id = TrackPopupMenu(hmenu,TPM_RETURNCMD | TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,NULL);
        DestroyMenu(hmenu);
        if (id == IDM_EDIT_COPY)
          SelCopy();
        else if (id == IDM_EDIT_SELECTALL)
          SelAll();
      }
      return 0;
  }
  return DefWindowProc(hwnd,umsg,wParam,lParam);
}


//=============================================================================
//
//  Preview_Create()
//
BOOL Preview_Create(HWND hwndParent,HINSTANCE hInstance)
{
  WNDCLASS wc;

  ZeroMemory(&wc,sizeof(wc));
  wc.style = CS_DBLCLKS;
  wc.lpfnWndProc = Preview_WndProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(NULL,IDC_ARROW);
  wc.lpszClassName = PREVIEW_CLASS;
  if (!RegisterClass(&wc))
    return(FALSE);

  hwndPreview = CreateWindowEx(
                  0,
                  PREVIEW_CLASS,
                  NULL,
                  WS_CHILD|WS_VSCROLL|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,
                  0,0,0,0,
                  hwndParent,
                  (HMENU)IDC_PREVIEWPANE,
                  hInstance,
                  NULL);
  if (hwndPreview)
    DarkMode_ApplyToControl(hwndPreview,L"DarkMode_Explorer");
  return(hwndPreview != NULL);
}


//=============================================================================
//
//  Preview_IsAvailable() - Only for Markdown
//
BOOL Preview_IsAvailable(const DOCUMENT *pDoc)
{
  return pDoc && pDoc->pLexCurrent && pDoc->pLexCurrent->iLexer == SCLEX_MARKDOWN;
}


//=============================================================================
//
//  Preview_Layout() - From MsgSize: the editor area in, the editor's part out
//
static void Arrange(RECT *prcEdit,BOOL bShowEditor)
{
  int mode = ModeOf(pCurDoc);
  RECT r = rcArea;
  *prcEdit = r;

  if (!hwndPreview)
    return;

  if (mode == PREVIEW_SOURCE) {
    if (IsWindowVisible(hwndPreview))
      ShowWindow(hwndPreview,SW_HIDE);
  }
  else {
    int x = r.left, cx = r.right - r.left;
    if (mode == PREVIEW_SPLIT) {
      int cxDivider = MulDiv(5,GetDpi(),96);
      int cxEdit = std::max(MulDiv(cx - cxDivider,iPreviewSplit,100),0);
      prcEdit->right = r.left + cxEdit;
      x = r.left + cxEdit;
      cx -= cxEdit;
    }
    SetWindowPos(hwndPreview,HWND_TOP,x,r.top,std::max(cx,0),std::max((int)(r.bottom - r.top),0),
      SWP_NOACTIVATE|SWP_SHOWWINDOW);
  }

  if (bShowEditor && hwndEdit) {
    BOOL bVisible = (GetWindowLong(hwndEdit,GWL_STYLE) & WS_VISIBLE) != 0;
    if (mode == PREVIEW_RENDERED && bVisible)
      ShowWindow(hwndEdit,SW_HIDE);
    else if (mode != PREVIEW_RENDERED && !bVisible)
      ShowWindow(hwndEdit,SW_SHOWNA);
  }

  if (mode != PREVIEW_SOURCE && (pShown != pCurDoc || bDirty || !pc.doc))
    PostRender();
}

void Preview_Layout(RECT *prcEdit)
{
  rcArea = *prcEdit;
  Arrange(prcEdit,TRUE);
}


//=============================================================================
//
//  Preview_DocSwitched() - After the active tab changed, or its mode
//
void Preview_DocSwitched()
{
  int mode = ModeOf(pCurDoc);
  HWND hwndFocus = GetFocus();

  Arrange(&rcEdit,TRUE);
  SetWindowPos(hwndEdit,NULL,rcEdit.left,rcEdit.top,
    rcEdit.right-rcEdit.left,rcEdit.bottom-rcEdit.top,SWP_NOZORDER|SWP_NOACTIVATE);

  // The editor keeps the focus, except in Rendered Only
  if (mode == PREVIEW_RENDERED) {
    if (hwndFocus == hwndEdit || hwndFocus == hwndPreview || hwndFocus == hwndMain || !hwndFocus)
      SetFocus(hwndPreview);
  }
  else if (hwndFocus == hwndPreview || (hwndFocus == NULL && GetActiveWindow() == hwndMain))
    SetFocus(hwndEdit);

  if (mode != PREVIEW_SOURCE && pShown == pCurDoc && !bDirty && pc.doc)
    InvalidateRect(hwndPreview,NULL,FALSE);
}


//=============================================================================
//
//  Preview_SetMode()
//
void Preview_SetMode(int mode)
{
  if (!Preview_IsAvailable(pCurDoc) || mode < 0 || mode >= PREVIEW_MODES)
    return;
  if (mode == pCurDoc->iPreviewMode)
    return;
  pCurDoc->iPreviewMode = mode;
  // Render before the window shows up
  if (mode != PREVIEW_SOURCE && (pShown != pCurDoc || bDirty || !pc.doc)) {
    Arrange(&rcEdit,FALSE);
    Render();
  }
  Preview_DocSwitched();
  Session_Changed();
}

void Preview_CycleMode()
{
  if (Preview_IsAvailable(pCurDoc))
    Preview_SetMode((pCurDoc->iPreviewMode + 1) % PREVIEW_MODES);
}


//=============================================================================
//
//  Preview_InitMenu() - View > Markdown Preview
//
void Preview_InitMenu(HMENU hmenu)
{
  BOOL bAvail = Preview_IsAvailable(pCurDoc);
  int i, j;

  for (i = 0; i < GetMenuItemCount(hmenu); i++) {
    HMENU hSub = GetSubMenu(hmenu,i);
    if (!hSub)
      continue;
    for (j = 0; j < GetMenuItemCount(hSub); j++) {
      HMENU hPreview = GetSubMenu(hSub,j);
      if (hPreview && GetMenuState(hPreview,IDM_VIEW_PREVIEW_SOURCE,MF_BYCOMMAND) != (UINT)-1)
        EnableMenuItem(hSub,j,MF_BYPOSITION|(bAvail ? MF_ENABLED : MF_GRAYED));
    }
  }
  for (i = IDM_VIEW_PREVIEW_SOURCE; i <= IDM_VIEW_PREVIEW_CYCLE; i++)
    EnableMenuItem(hmenu,i,MF_BYCOMMAND|(bAvail ? MF_ENABLED : MF_GRAYED));
  CheckMenuRadioItem(hmenu,IDM_VIEW_PREVIEW_SOURCE,IDM_VIEW_PREVIEW_RENDERED,
    IDM_VIEW_PREVIEW_SOURCE + ModeOf(pCurDoc),MF_BYCOMMAND);
}


//=============================================================================
//
//  Notifications from the editor
//
void Preview_TextChanged(const DOCUMENT *pDoc)
{
  if (!hwndPreview || pDoc != pShown)
    return;
  bDirty = TRUE;
  if (pDoc == pCurDoc && ModeOf(pCurDoc) != PREVIEW_SOURCE)
    SetTimer(hwndPreview,IDT_PREVIEW_TEXT,TypingDelay(),NULL);
}

// Another scheme than Markdown: back to Source Only
void Preview_LexerChanged(DOCUMENT *pDoc)
{
  if (!pDoc || pDoc->iPreviewMode == PREVIEW_SOURCE || Preview_IsAvailable(pDoc))
    return;
  pDoc->iPreviewMode = PREVIEW_SOURCE;
  if (hwndPreview)
    PostMessage(hwndPreview,WM_PREVIEW_UPDATE,0,0);
  Session_Changed();
}

void Preview_DocClosed(const DOCUMENT *pDoc)
{
  mapScroll.erase(pDoc);
  setBarHidden.erase(pDoc);
  if (pDoc == pShown) {
    pShown = NULL;
    pc.pDoc = NULL;
    vBlocks.clear();
    riHtml = riBody = riArticle = nullptr;
    bFastDraw = FALSE;
    elPressed = nullptr;
    pc.doc.reset();
    pc.ClearImages();
    iScroll = 0;
  }
}

void Preview_ApplyColorMode()
{
  if (!hwndPreview)
    return;
  DarkMode_ApplyToControl(hwndPreview,L"DarkMode_Explorer");
  if (pc.doc) {
    bDirty = TRUE;
    if (ModeOf(pCurDoc) != PREVIEW_SOURCE)
      PostRender();
  }
  InvalidateRect(hwndPreview,NULL,FALSE);
}

// The preview has the keyboard focus: Copy and Select All are its own
BOOL Preview_HasFocus()
{
  return hwndPreview && GetFocus() == hwndPreview && pc.doc && pShown == pCurDoc &&
         ModeOf(pCurDoc) != PREVIEW_SOURCE;
}

BOOL Preview_CanCopy()
{
  return Preview_HasFocus() && SelHasText();
}

void Preview_Copy()
{
  if (Preview_HasFocus())
    SelCopy();
}

void Preview_SelectAll()
{
  if (Preview_HasFocus())
    SelAll();
}

HWND Preview_GetFocusWindow()
{
  return (hwndPreview && ModeOf(pCurDoc) == PREVIEW_RENDERED) ? hwndPreview : hwndEdit;
}

// From the message loop: the wheel scrolls the preview under the mouse
void Preview_PreTranslate(MSG *pmsg)
{
  if (pmsg->message == WM_MOUSEWHEEL && hwndPreview && pmsg->hwnd != hwndPreview && IsWindowVisible(hwndPreview)) {
    POINT pt = { GET_X_LPARAM(pmsg->lParam),GET_Y_LPARAM(pmsg->lParam) };
    if (WindowFromPoint(pt) == hwndPreview)
      pmsg->hwnd = hwndPreview;
  }
}


///   End of Preview.cpp   ///
