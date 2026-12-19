// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#include "core/stdafx.h"
#include "TableBrowser.h"
#include "PlaySession.h"

#include "FreeImage.h"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <d3d11.h>

#include <fstream>
#include <map>
#include <unordered_map>

namespace GV
{

namespace
{

constexpr float W = 1920.f, H = 1080.f;
constexpr float MARGIN = 96.f;
constexpr float GRID_TOP = 188.f, GRID_BOTTOM = 968.f;
constexpr int COLUMNS = 3;
constexpr float CARD_W = 344.f, CARD_H = 194.f, CARD_GAP = 28.f, ROW_H = 260.f;
constexpr float PANEL_X = 1248.f, PANEL_W = 552.f;

struct Color
{
   uint8_t r, g, b;
};
constexpr Color WHITE { 255, 255, 255 }, SOFT { 186, 192, 208 }, DIM { 136, 142, 160 }, ACCENT { 255, 61, 154 }, GOOD { 74, 214, 130 }, WARN { 255, 184, 64 }, CARD { 34, 37, 50 },
   PANEL { 22, 24, 33 }, BACK { 11, 12, 18 };

enum class Font { Title, Heading, Body, Small, Glyph, COUNT };
enum class Key { None, Up, Down, Left, Right, A, B, X, Y, PrevTab, NextTab, PageUp, PageDown };
enum class Screen { List, Search, MissingRom, Leave };
using Lines = std::vector<std::pair<std::string, Color>>;

const char* const KEY_ROWS[] = { "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789" };
constexpr size_t SEARCH_MAX = 24;

float Limit(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

std::string Upper(std::string s)
{
   for (char& c : s)
      c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
   return s;
}

// Any picture file -> RGBA at the size it is shown, cut to fill it, corners rounded. nullptr: unreadable, or just black
SDL_Surface* LoadPicture(const std::string& path, int width, int height, float radius)
{
   std::ifstream f(PathFromUTF8(path), std::ios::binary);
   if (!f)
      return nullptr;
   std::vector<char> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
   if (data.empty())
      return nullptr;
   FIMEMORY* const memory = FreeImage_OpenMemory(reinterpret_cast<BYTE*>(data.data()), static_cast<DWORD>(data.size()));
   const FREE_IMAGE_FORMAT format = FreeImage_GetFileTypeFromMemory(memory, static_cast<int>(data.size()));
   FIBITMAP* const dib = format == FIF_UNKNOWN ? nullptr : FreeImage_LoadFromMemory(format, memory, 0);
   FreeImage_CloseMemory(memory);
   if (dib == nullptr)
      return nullptr;
   FIBITMAP* const full = FreeImage_ConvertTo32Bits(dib);
   FreeImage_Unload(dib);
   if (full == nullptr)
      return nullptr;
   const int w = static_cast<int>(FreeImage_GetWidth(full)), h = static_cast<int>(FreeImage_GetHeight(full));
   int cw = w, ch = h;
   if (w * height > h * width)
      cw = h * width / height;
   else
      ch = w * height / width;
   const int left = (w - cw) / 2, top = (h - ch) / 2;
   FIBITMAP* const cut = FreeImage_Copy(full, left, top, left + cw, top + ch);
   FreeImage_Unload(full);
   FIBITMAP* const scaled = cut ? FreeImage_Rescale(cut, width, height, FILTER_BILINEAR) : nullptr;
   if (cut)
      FreeImage_Unload(cut);
   if (scaled == nullptr)
      return nullptr;
   SDL_Surface* const out = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
   uint64_t light = 0;
   for (int y = 0; out && y < height; y++)
   {
      const BYTE* src = FreeImage_GetScanLine(scaled, height - 1 - y);
      uint8_t* dst = static_cast<uint8_t*>(out->pixels) + y * out->pitch;
      const float py = static_cast<float>(y) + 0.5f;
      const float dy = fmaxf(radius - py, py - (static_cast<float>(height) - radius));
      for (int x = 0; x < width; x++, src += 4, dst += 4)
      {
         dst[0] = src[FI_RGBA_RED];
         dst[1] = src[FI_RGBA_GREEN];
         dst[2] = src[FI_RGBA_BLUE];
         light += dst[0] + dst[1] + dst[2];
         const float px = static_cast<float>(x) + 0.5f;
         const float dx = fmaxf(radius - px, px - (static_cast<float>(width) - radius));
         const float edge = dx > 0.f && dy > 0.f ? radius - sqrtf(dx * dx + dy * dy) + 0.5f : 1.f;
         dst[3] = static_cast<uint8_t>(255.f * Limit(edge, 0.f, 1.f));
      }
   }
   FreeImage_Unload(scaled);
   if (out && light < static_cast<uint64_t>(width) * height * 3 * 6)
   {
      SDL_DestroySurface(out);
      return nullptr;
   }
   return out;
}

class Browser
{
public:
   Browser(TableLibrary& library, const std::string& installDir)
      : m_library(library)
      , m_installDir(installDir)
   {
   }
   ~Browser() { Close(); }

   bool Open();
   std::string Run();
   bool AskMissingRom(const TableEntry& table, const RomState& rom);

private:
   void Close();
   void Step(); // one frame
   void HandleEvent(const SDL_Event& e);
   void Hold(Key key);
   void RepeatKeys();
   void Press(Key key);
   void PressInSearch(Key key);
   void SearchChanged();
   void Choose(const TableEntry& table);
   void RefreshList();
   void RunTestScript();
   void OpenPads();

   void Draw();
   void DrawBackground();
   void DrawHeader();
   void DrawGrid();
   void DrawCard(const TableEntry& t, float x, float y, bool selected);
   void DrawPanel();
   void DrawEmpty();
   void DrawFooter();
   void DrawSearch();
   void DrawDialog(const std::string& title, const Lines& lines, const std::string& yes, const std::string& no);
   float DrawHint(char glyph, const std::string& text, float x, float y);
   void DrawLoading(const std::string& title);
   void Shade();

   SDL_Texture* GetText(Font font, const std::string& text);
   float TextWidth(Font font, const std::string& text);
   void Text(Font font, const std::string& text, float x, float y, Color color, float alpha = 1.f, float align = 0.f);
   std::string Fit(Font font, const std::string& text, float width);
   std::vector<std::string> Wrap(Font font, const std::string& text, float width, size_t maxLines);
   void Box(float x, float y, float w, float h, Color color, float alpha = 1.f);
   void Outline(float x, float y, float w, float h, Color color);
   void Pill(float x, float y, float w, float h, Color color, float alpha = 1.f);
   SDL_Texture* GetCover(const std::string& path);
   SDL_Texture* MakeRound(int size, float radius, float line);

   TableLibrary& m_library;
   const std::string m_installDir;
   bool m_sdl = false;
   SDL_Window* m_window = nullptr;
   SDL_Renderer* m_renderer = nullptr;
   TTF_Font* m_fonts[static_cast<int>(Font::COUNT)] = {};
   float m_textScale = 1.f;
   bool m_ttf = false;
   SDL_Texture* m_box = nullptr;
   SDL_Texture* m_outline = nullptr;
   SDL_Texture* m_circle = nullptr;
   SDL_Texture* m_shade = nullptr;
   struct CachedText
   {
      SDL_Texture* texture;
      uint64_t used;
   };
   std::unordered_map<std::string, CachedText> m_texts;
   struct Cover
   {
      SDL_Texture* texture = nullptr;
      SDL_Texture* blurred = nullptr;
      uint64_t used = 0;
      uint64_t loaded = 0;
   };
   std::map<std::string, Cover> m_covers;
   bool m_coverLoaded = false;
   std::vector<SDL_Gamepad*> m_pads;
   uint64_t m_nextPadCheck = 0;

   Screen m_screen = Screen::List;
   int m_tab = 0; // all, favorites, recent
   int m_selected = 0;
   float m_scroll = 0.f;
   float m_focusX = 0.f, m_focusY = 0.f;
   bool m_focusReady = false;
   std::string m_search;
   int m_keyX = 0, m_keyY = 0;
   std::vector<TableEntry> m_all;
   std::vector<TableEntry> m_list;
   unsigned int m_revision = 0;
   TableEntry m_chosen;
   RomState m_chosenRom;
   std::string m_romKnownFor;
   RomState m_romKnown;
   std::string m_result;
   bool m_done = false;
   bool m_visible = true;
   bool m_deviceLost = false;

   Key m_held = Key::None;
   uint64_t m_heldSince = 0, m_nextRepeat = 0;
   Key m_stick = Key::None;
   bool m_leftTrigger = false, m_rightTrigger = false;
   uint64_t m_now = 0, m_last = 0;
   float m_dt = 0.016f;
   std::string m_backPath, m_backPrev;
   float m_backFade = 1.f;

   // the list opens where it was before the table
   static inline std::string s_lastPath;
   static inline int s_lastTab = 0;
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Window, fonts, pictures

bool Browser::Open()
{
   // As large as the window the console gives, also on a sharper TV mode: with another size the list was cut off, and the
   // console reset the graphics when the window went from the list to a table or back
   SDL_SetHint("SDL_WINRT_FIT_WINDOW", "1");
   if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
      return false;
   m_sdl = true;
   SDL_SetHint(SDL_HINT_RENDER_DRIVER, "direct3d11");
   SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
   if (SDL_GetHintBoolean("VPX_XBOX_APP", false))
      flags |= SDL_WINDOW_FULLSCREEN;
   m_window = SDL_CreateWindow("Visual Pinball", static_cast<int>(W), static_cast<int>(H), flags);
   if (m_window == nullptr)
      return false;
   m_renderer = SDL_CreateRenderer(m_window, nullptr);
   if (m_renderer == nullptr)
      return false;
   SDL_SetRenderVSync(m_renderer, 1);
   SDL_SetRenderLogicalPresentation(m_renderer, static_cast<int>(W), static_cast<int>(H), SDL_LOGICAL_PRESENTATION_LETTERBOX);
   SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

   m_ttf = TTF_Init();
   if (!m_ttf)
      return false;
   int pw = 0, ph = 0;
   SDL_GetCurrentRenderOutputSize(m_renderer, &pw, &ph);
   m_textScale = Limit(static_cast<float>(ph) / H, 1.f, 2.f); // letters are as sharp as the screen
   const auto open = [this](Font font, const char* name, float size)
   {
      TTF_Font* f = TTF_OpenFont((std::string("C:\\Windows\\Fonts\\") + name).c_str(), size * m_textScale);
      if (f == nullptr)
         f = TTF_OpenFont((m_installDir + "assets\\LiberationSans-Regular.ttf").c_str(), size * m_textScale);
      m_fonts[static_cast<int>(font)] = f;
      return f != nullptr;
   };
   if (!open(Font::Title, "seguisb.ttf", 44.f) || !open(Font::Heading, "seguisb.ttf", 32.f) || !open(Font::Body, "segoeui.ttf", 26.f) || !open(Font::Small, "segoeui.ttf", 22.f)
      || !open(Font::Glyph, "segoeuib.ttf", 20.f))
      return false;

   m_box = MakeRound(64, 16.f, 0.f);
   m_outline = MakeRound(64, 20.f, 4.f);
   m_circle = MakeRound(96, 48.f, 0.f);
   // Darkens the picture behind the list, most at the bottom
   if (SDL_Surface* const s = SDL_CreateSurface(1, 64, SDL_PIXELFORMAT_RGBA32); s)
   {
      for (int y = 0; y < 64; y++)
      {
         uint8_t* const p = static_cast<uint8_t*>(s->pixels) + y * s->pitch;
         p[0] = BACK.r;
         p[1] = BACK.g;
         p[2] = BACK.b;
         p[3] = static_cast<uint8_t>(168 + y * 72 / 63);
      }
      m_shade = SDL_CreateTextureFromSurface(m_renderer, s);
      SDL_DestroySurface(s);
   }
   m_now = m_last = SDL_GetTicks();
   return m_box && m_outline && m_circle && m_shade;
}

void Browser::Close()
{
   for (SDL_Gamepad* const pad : m_pads)
      SDL_CloseGamepad(pad);
   m_pads.clear();
   for (const auto& [key, text] : m_texts)
      SDL_DestroyTexture(text.texture);
   m_texts.clear();
   for (const auto& [key, cover] : m_covers)
   {
      SDL_DestroyTexture(cover.texture);
      SDL_DestroyTexture(cover.blurred);
   }
   m_covers.clear();
   for (SDL_Texture** const t : { &m_box, &m_outline, &m_circle, &m_shade })
   {
      SDL_DestroyTexture(*t);
      *t = nullptr;
   }
   for (TTF_Font*& font : m_fonts)
   {
      if (font)
         TTF_CloseFont(font);
      font = nullptr;
   }
   if (m_ttf)
      TTF_Quit();
   m_ttf = false;
   if (m_renderer)
   {
      // Direct3D 11 lets go of a window only when its work is flushed, and the Xbox app's one window takes one swap chain
      // at a time: without this the table could not open its own
      ID3D11Device* const device = static_cast<ID3D11Device*>(SDL_GetPointerProperty(SDL_GetRendererProperties(m_renderer), SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, nullptr));
      ID3D11DeviceContext* context = nullptr;
      if (device)
         device->GetImmediateContext(&context);
      HMODULE d3d11 = nullptr; // (SDL unloads Direct3D with its renderer: keep it until the context is released)
      GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"d3d11.dll", &d3d11);
      if (device) // (a reset by the console shows here first)
         SDL_Log("Table list closes, graphics device state 0x%08X", static_cast<unsigned int>(device->GetDeviceRemovedReason()));
      SDL_DestroyRenderer(m_renderer);
      m_renderer = nullptr;
      if (context)
      {
         context->ClearState();
         context->Flush();
         context->Release();
      }
   }
   if (m_window)
      SDL_DestroyWindow(m_window);
   m_window = nullptr;
   if (m_sdl)
      SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD);
   m_sdl = false;
}

// A white rounded square (line 0) or its outline, stretched and coloured when drawn
SDL_Texture* Browser::MakeRound(int size, float radius, float line)
{
   SDL_Surface* const s = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_RGBA32);
   if (s == nullptr)
      return nullptr;
   const float half = static_cast<float>(size) / 2.f;
   for (int y = 0; y < size; y++)
      for (int x = 0; x < size; x++)
      {
         const float qx = fabsf(static_cast<float>(x) + 0.5f - half) - (half - radius), qy = fabsf(static_cast<float>(y) + 0.5f - half) - (half - radius);
         const float ox = fmaxf(qx, 0.f), oy = fmaxf(qy, 0.f);
         const float d = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.f) - radius; // below 0: inside
         float a = Limit(0.5f - d, 0.f, 1.f);
         if (line > 0.f)
            a = fminf(a, Limit(d + line + 0.5f, 0.f, 1.f));
         uint8_t* const p = static_cast<uint8_t*>(s->pixels) + y * s->pitch + x * 4;
         p[0] = p[1] = p[2] = 255;
         p[3] = static_cast<uint8_t>(a * 255.f);
      }
   SDL_Texture* const t = SDL_CreateTextureFromSurface(m_renderer, s);
   SDL_DestroySurface(s);
   return t;
}

SDL_Texture* Browser::GetText(Font font, const std::string& text)
{
   const std::string key = std::to_string(static_cast<int>(font)) + text;
   if (const auto it = m_texts.find(key); it != m_texts.end())
   {
      it->second.used = m_now;
      return it->second.texture;
   }
   if (m_texts.size() > 400)
      std::erase_if(m_texts,
         [this](const auto& e)
         {
            if (m_now - e.second.used < 2000)
               return false;
            SDL_DestroyTexture(e.second.texture);
            return true;
         });
   SDL_Surface* const s = TTF_RenderText_Blended(m_fonts[static_cast<int>(font)], text.c_str(), 0, { 255, 255, 255, 255 });
   SDL_Texture* const t = s ? SDL_CreateTextureFromSurface(m_renderer, s) : nullptr;
   SDL_DestroySurface(s);
   m_texts[key] = { t, m_now };
   return t;
}

float Browser::TextWidth(Font font, const std::string& text)
{
   int w = 0, h = 0;
   TTF_GetStringSize(m_fonts[static_cast<int>(font)], text.c_str(), 0, &w, &h);
   return static_cast<float>(w) / m_textScale;
}

void Browser::Text(Font font, const std::string& text, float x, float y, Color color, float alpha, float align)
{
   SDL_Texture* const t = text.empty() ? nullptr : GetText(font, text);
   if (t == nullptr)
      return;
   const float w = static_cast<float>(t->w) / m_textScale, h = static_cast<float>(t->h) / m_textScale;
   SDL_SetTextureColorMod(t, color.r, color.g, color.b);
   SDL_SetTextureAlphaModFloat(t, alpha);
   const SDL_FRect dst { roundf(x - w * align), roundf(y), w, h };
   SDL_RenderTexture(m_renderer, t, nullptr, &dst);
}

std::string Browser::Fit(Font font, const std::string& text, float width)
{
   if (TextWidth(font, text) <= width)
      return text;
   int measured = 0;
   size_t length = 0;
   TTF_MeasureString(m_fonts[static_cast<int>(font)], text.c_str(), 0, static_cast<int>((width - TextWidth(font, "...")) * m_textScale), &measured, &length);
   return trim_string(text.substr(0, length)) + "...";
}

std::vector<std::string> Browser::Wrap(Font font, const std::string& text, float width, size_t maxLines)
{
   std::vector<std::string> lines;
   std::istringstream words(text);
   std::string word, line;
   while (words >> word)
   {
      const std::string longer = line.empty() ? word : line + ' ' + word;
      if (line.empty() || TextWidth(font, longer) <= width || lines.size() + 1 == maxLines) // (too long a last line is cut below)
         line = longer;
      else
      {
         lines.push_back(line);
         line = word;
      }
   }
   if (!line.empty())
      lines.push_back(line);
   for (std::string& l : lines)
      l = Fit(font, l, width);
   return lines;
}

void Browser::Box(float x, float y, float w, float h, Color color, float alpha)
{
   SDL_SetTextureColorMod(m_box, color.r, color.g, color.b);
   SDL_SetTextureAlphaModFloat(m_box, alpha);
   const SDL_FRect dst { x, y, w, h };
   SDL_RenderTexture9Grid(m_renderer, m_box, nullptr, 20.f, 20.f, 20.f, 20.f, fminf(1.f, h / 48.f), &dst);
}

void Browser::Outline(float x, float y, float w, float h, Color color)
{
   SDL_SetTextureColorMod(m_outline, color.r, color.g, color.b);
   const SDL_FRect dst { x, y, w, h };
   SDL_RenderTexture9Grid(m_renderer, m_outline, nullptr, 24.f, 24.f, 24.f, 24.f, 1.f, &dst);
}

void Browser::Pill(float x, float y, float w, float h, Color color, float alpha)
{
   SDL_SetTextureColorMod(m_circle, color.r, color.g, color.b);
   SDL_SetTextureAlphaModFloat(m_circle, alpha);
   const SDL_FRect dst { x, y, w, h };
   if (w == h)
      SDL_RenderTexture(m_renderer, m_circle, nullptr, &dst);
   else
      SDL_RenderTexture9Grid(m_renderer, m_circle, nullptr, 47.f, 47.f, 47.f, 47.f, h / 96.f, &dst);
}

void Browser::Shade()
{
   const SDL_FRect all { 0.f, 0.f, W, H };
   SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 180);
   SDL_RenderFillRect(m_renderer, &all);
}

SDL_Texture* Browser::GetCover(const std::string& path)
{
   if (path.empty())
      return nullptr;
   if (const auto it = m_covers.find(path); it != m_covers.end())
   {
      it->second.used = m_now;
      return it->second.texture;
   }
   if (m_coverLoaded) // one new picture in a frame keeps scrolling smooth
      return nullptr;
   m_coverLoaded = true;
   if (m_covers.size() > 60)
      std::erase_if(m_covers,
         [this](const auto& e)
         {
            if (m_now - e.second.used < 4000)
               return false;
            SDL_DestroyTexture(e.second.texture);
            SDL_DestroyTexture(e.second.blurred);
            return true;
         });
   Cover cover;
   cover.used = cover.loaded = m_now;
   if (SDL_Surface* const s = LoadPicture(path, 864, 486, 30.f); s)
   {
      cover.texture = SDL_CreateTextureFromSurface(m_renderer, s);
      // Made small here and drawn over the whole screen: a soft blur
      SDL_Surface* tiny = s;
      for (const auto& [w, h] : { std::pair(216, 122), std::pair(54, 30), std::pair(20, 12) })
      {
         SDL_Surface* const next = tiny ? SDL_ScaleSurface(tiny, w, h, SDL_SCALEMODE_LINEAR) : nullptr;
         if (tiny != s)
            SDL_DestroySurface(tiny);
         tiny = next;
      }
      if (tiny)
         cover.blurred = SDL_CreateTextureFromSurface(m_renderer, tiny);
      SDL_DestroySurface(tiny);
      SDL_DestroySurface(s);
   }
   m_covers[path] = cover;
   return cover.texture;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Controller and keyboard

static std::string s_padReport; // for the log

void Browser::OpenPads()
{
   if (m_now < m_nextPadCheck)
      return;
   m_nextPadCheck = m_now + 1000; // (on Xbox the event for a new controller does not always come)
   int count = 0;
   if (SDL_JoystickID* const ids = SDL_GetGamepads(&count); ids)
   {
      for (int i = 0; i < count; i++)
         if (SDL_GetGamepadFromID(ids[i]) == nullptr)
            if (SDL_Gamepad* const pad = SDL_OpenGamepad(ids[i]); pad)
            {
               m_pads.push_back(pad);
               const char* const name = SDL_GetGamepadName(pad);
               s_padReport += std::string(name ? name : "controller") + "; ";
            }
      SDL_free(ids);
   }
}

void Browser::Hold(Key key)
{
   m_held = key;
   m_heldSince = m_now;
   m_nextRepeat = m_now + 380;
   Press(key);
}

void Browser::RepeatKeys()
{
   if (m_held == Key::None || m_now < m_nextRepeat)
      return;
   m_nextRepeat = m_now + (m_now - m_heldSince > 1500 ? 55 : 110);
   Press(m_held);
}

void Browser::HandleEvent(const SDL_Event& e)
{
   switch (e.type)
   {
   case SDL_EVENT_QUIT: m_done = true; break;
   case SDL_EVENT_RENDER_DEVICE_RESET:
   case SDL_EVENT_RENDER_DEVICE_LOST: m_deviceLost = true; break;
   case SDL_EVENT_WINDOW_MINIMIZED:
   case SDL_EVENT_WILL_ENTER_BACKGROUND:
      m_visible = false;
      m_held = Key::None; // (the release of a button is not seen from there)
      m_stick = Key::None;
      m_leftTrigger = m_rightTrigger = false;
      break;
   case SDL_EVENT_WINDOW_RESTORED:
   case SDL_EVENT_DID_ENTER_FOREGROUND: m_visible = true; break;
   case SDL_EVENT_GAMEPAD_REMOVED:
      std::erase_if(m_pads,
         [&e](SDL_Gamepad* pad)
         {
            if (SDL_GetGamepadID(pad) != e.gdevice.which)
               return false;
            SDL_CloseGamepad(pad);
            return true;
         });
      m_held = Key::None;
      m_stick = Key::None;
      m_leftTrigger = m_rightTrigger = false;
      break;
   case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
      if (s_padReport.find("pressed") == std::string::npos)
         s_padReport += "pressed; ";
      switch (e.gbutton.button)
      {
      case SDL_GAMEPAD_BUTTON_DPAD_UP: Hold(Key::Up); break;
      case SDL_GAMEPAD_BUTTON_DPAD_DOWN: Hold(Key::Down); break;
      case SDL_GAMEPAD_BUTTON_DPAD_LEFT: Hold(Key::Left); break;
      case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: Hold(Key::Right); break;
      case SDL_GAMEPAD_BUTTON_SOUTH: Press(Key::A); break;
      case SDL_GAMEPAD_BUTTON_EAST: Press(Key::B); break;
      case SDL_GAMEPAD_BUTTON_WEST: Press(Key::X); break;
      case SDL_GAMEPAD_BUTTON_NORTH: Press(Key::Y); break;
      case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: Press(Key::PrevTab); break;
      case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: Press(Key::NextTab); break;
      default: break;
      }
      break;
   case SDL_EVENT_GAMEPAD_BUTTON_UP:
      if (e.gbutton.button >= SDL_GAMEPAD_BUTTON_DPAD_UP && e.gbutton.button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
         m_held = Key::None;
      break;
   case SDL_EVENT_GAMEPAD_AXIS_MOTION:
      if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
      {
         const bool left = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
         bool& down = left ? m_leftTrigger : m_rightTrigger;
         const bool now = e.gaxis.value > (down ? 8000 : 16000);
         if (now && !down)
            Hold(left ? Key::PageUp : Key::PageDown);
         else if (!now && down)
            m_held = Key::None;
         down = now;
      }
      else if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)
      {
         SDL_Gamepad* const pad = SDL_GetGamepadFromID(e.gaxis.which);
         const int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
         const int limit = m_stick == Key::None ? 18000 : 12000;
         Key key = Key::None;
         if (abs(x) > limit || abs(y) > limit)
            key = abs(x) > abs(y) ? (x < 0 ? Key::Left : Key::Right) : (y < 0 ? Key::Up : Key::Down);
         if (key != m_stick)
         {
            m_stick = key;
            if (key == Key::None)
               m_held = Key::None;
            else
               Hold(key);
         }
      }
      break;
   case SDL_EVENT_KEY_DOWN:
   {
      const SDL_Keycode k = e.key.key;
      if (m_screen == Screen::Search)
      {
         // A keyboard types into the search directly
         if (k == SDLK_BACKSPACE)
         {
            Press(Key::X);
            break;
         }
         if ((k >= SDLK_A && k <= SDLK_Z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE)
         {
            if (m_search.size() < SEARCH_MAX)
               m_search += static_cast<char>(toupper(static_cast<int>(k)));
            SearchChanged();
            break;
         }
         if (k == SDLK_RETURN)
         {
            Press(Key::B); // done
            break;
         }
      }
      static const std::map<SDL_Keycode, Key> keys { { SDLK_UP, Key::Up }, { SDLK_DOWN, Key::Down }, { SDLK_LEFT, Key::Left }, { SDLK_RIGHT, Key::Right }, { SDLK_RETURN, Key::A },
         { SDLK_ESCAPE, Key::B }, { SDLK_S, Key::X }, { SDLK_F, Key::Y }, { SDLK_Q, Key::PrevTab }, { SDLK_E, Key::NextTab }, { SDLK_PAGEUP, Key::PageUp }, { SDLK_PAGEDOWN, Key::PageDown } };
      if (const auto it = keys.find(k); it != keys.end())
         Press(it->second);
      break;
   }
   default: break;
   }
}

void Browser::SearchChanged()
{
   m_selected = 0;
   m_list.clear();
   m_revision = 0; // filter again
}

void Browser::PressInSearch(Key key)
{
   const auto rowLength = [this] { return static_cast<int>(strlen(KEY_ROWS[m_keyY])); };
   switch (key)
   {
   case Key::Up: m_keyY = (m_keyY + 3) % 4; break;
   case Key::Down: m_keyY = (m_keyY + 1) % 4; break;
   case Key::Left: m_keyX = (m_keyX + rowLength() - 1) % rowLength(); break;
   case Key::Right: m_keyX = (m_keyX + 1) % rowLength(); break;
   case Key::A:
      if (m_search.size() < SEARCH_MAX)
         m_search += KEY_ROWS[m_keyY][m_keyX];
      SearchChanged();
      break;
   case Key::Y:
      if (!m_search.empty() && m_search.size() < SEARCH_MAX)
         m_search += ' ';
      SearchChanged();
      break;
   case Key::X:
      if (!m_search.empty())
         m_search.pop_back();
      SearchChanged();
      break;
   case Key::B: m_screen = Screen::List; break;
   default: break;
   }
   m_keyX = std::min(m_keyX, rowLength() - 1);
}

void Browser::Press(Key key)
{
   const int count = static_cast<int>(m_list.size());
   if (m_screen == Screen::Search)
   {
      PressInSearch(key);
      return;
   }
   if (m_screen == Screen::MissingRom)
   {
      if (key == Key::A)
      {
         m_result = m_chosen.path;
         m_done = true;
      }
      else if (key == Key::B)
      {
         m_screen = Screen::List;
         m_romKnownFor.clear(); // look again: the player may add it now
      }
      return;
   }
   if (m_screen == Screen::Leave)
   {
      if (key == Key::A)
         m_done = true;
      else if (key == Key::B)
         m_screen = Screen::List;
      return;
   }
   switch (key)
   {
   case Key::Left:
      if (m_selected % COLUMNS > 0)
         m_selected--;
      break;
   case Key::Right:
      if (m_selected % COLUMNS < COLUMNS - 1 && m_selected + 1 < count)
         m_selected++;
      break;
   case Key::Up:
      if (m_selected >= COLUMNS)
         m_selected -= COLUMNS;
      break;
   case Key::Down:
      if (m_selected / COLUMNS < (count - 1) / COLUMNS)
         m_selected = std::min(m_selected + COLUMNS, count - 1);
      break;
   case Key::PageUp: m_selected = m_selected >= COLUMNS * 3 ? m_selected - COLUMNS * 3 : 0; break;
   case Key::PageDown: m_selected = std::max(std::min(m_selected + COLUMNS * 3, count - 1), 0); break;
   case Key::PrevTab:
   case Key::NextTab:
      m_tab = (m_tab + (key == Key::NextTab ? 1 : 2)) % 3;
      m_scroll = 0.f;
      m_focusReady = false;
      SearchChanged();
      break;
   case Key::A:
      if (m_selected < count)
         Choose(m_list[m_selected]);
      else if (m_all.empty() && !m_library.IsScanning())
      {
         m_result = m_installDir + "tables\\test000-default-table.vpx";
         m_done = true;
      }
      break;
   case Key::Y:
      if (m_selected < count)
         m_library.SetFavorite(m_list[m_selected].path, !m_list[m_selected].favorite);
      break;
   case Key::X:
      if (!m_all.empty())
         m_screen = Screen::Search;
      break;
   case Key::B:
      if (m_search.empty())
         m_screen = Screen::Leave;
      else
      {
         m_search.clear();
         SearchChanged();
      }
      break;
   default: break;
   }
}

void Browser::Choose(const TableEntry& table)
{
   m_chosen = table;
   if (!m_chosen.described)
      TableLibrary::Describe(m_chosen);
   s_lastPath = m_chosen.path;
   s_lastTab = m_tab;
   m_chosenRom = m_library.CheckRom(m_chosen.path, m_chosen.rom);
   if (m_chosenRom.needed && !m_chosenRom.present)
   {
      m_screen = Screen::MissingRom;
      return;
   }
   m_result = m_chosen.path;
   m_done = true;
}

void Browser::RefreshList()
{
   const unsigned int revision = m_library.GetRevision();
   if (revision == m_revision)
      return;
   m_revision = revision;
   const std::string keep = m_selected > 0 && m_selected < static_cast<int>(m_list.size()) ? m_list[m_selected].path : std::string();
   m_all = m_library.GetTables();
   std::erase_if(m_all, [](const TableEntry& t) { return t.size == 0; }); // on a drive that is not plugged in
   m_list.clear();
   const std::string search = Upper(trim_string(m_search));
   for (const TableEntry& t : m_all)
      if ((m_tab != 1 || t.favorite) && (m_tab != 2 || t.lastPlayed != 0)
         && (search.empty() || Upper(t.title).find(search) != std::string::npos || Upper(t.author).find(search) != std::string::npos))
         m_list.push_back(t);
   if (m_tab == 2)
      std::ranges::sort(m_list, [](const TableEntry& a, const TableEntry& b) { return a.lastPlayed > b.lastPlayed; });
   else
      std::ranges::sort(m_list, [](const TableEntry& a, const TableEntry& b) { return _stricmp(a.title.c_str(), b.title.c_str()) < 0; });
   for (size_t i = 0; !keep.empty() && i < m_list.size(); i++)
      if (m_list[i].path == keep)
         m_selected = static_cast<int>(i);
   m_selected = std::max(std::min(m_selected, static_cast<int>(m_list.size()) - 1), 0);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Drawing

void Browser::DrawBackground()
{
   SDL_SetRenderDrawColor(m_renderer, BACK.r, BACK.g, BACK.b, 255);
   SDL_RenderClear(m_renderer);
   const std::string wanted = m_selected < static_cast<int>(m_list.size()) ? m_list[m_selected].cover : std::string();
   if (wanted != m_backPath)
   {
      m_backPrev = m_backPath;
      m_backPath = wanted;
      m_backFade = 0.f;
   }
   m_backFade = fminf(m_backFade + m_dt * 3.f, 1.f);
   const auto draw = [this](const std::string& path, float alpha)
   {
      GetCover(path);
      const auto it = m_covers.find(path);
      if (it == m_covers.end() || it->second.blurred == nullptr)
         return;
      SDL_SetTextureAlphaModFloat(it->second.blurred, alpha);
      const SDL_FRect dst { -60.f, -60.f, W + 120.f, H + 120.f };
      SDL_RenderTexture(m_renderer, it->second.blurred, nullptr, &dst);
   };
   if (m_backFade < 1.f)
      draw(m_backPrev, 1.f - m_backFade);
   draw(m_backPath, m_backFade);
   const SDL_FRect all { 0.f, 0.f, W, H };
   SDL_RenderTexture(m_renderer, m_shade, nullptr, &all);
}

void Browser::DrawHeader()
{
   Text(Font::Title, "Visual Pinball", MARGIN, 58.f, WHITE);
   static const char* const tabs[] = { "All Tables", "Favorites", "Recent" };
   float x = MARGIN + TextWidth(Font::Title, "Visual Pinball") + 72.f;
   const auto shoulder = [this](const char* name, float left)
   {
      Box(left, 74.f, 50.f, 34.f, WHITE, 0.16f);
      Text(Font::Glyph, name, left + 25.f, 77.f, WHITE, 0.9f, 0.5f);
   };
   shoulder("LB", x);
   x += 82.f;
   for (int i = 0; i < 3; i++)
   {
      const float w = TextWidth(Font::Body, tabs[i]);
      Text(Font::Body, tabs[i], x, 72.f, i == m_tab ? WHITE : DIM);
      if (i == m_tab)
         Pill(x, 116.f, w, 5.f, ACCENT);
      x += w + (i < 2 ? 48.f : 32.f);
   }
   shoulder("RB", x);

   std::string right = std::to_string(m_list.size()) + (m_list.size() == 1 ? " Table" : " Tables");
   if (!m_search.empty())
      right = "\"" + m_search + "\"   " + right;
   if (m_library.IsScanning())
      right = "Looking For Tables   " + right;
   Text(Font::Body, right, W - MARGIN, 72.f, SOFT, 1.f, 1.f);
}

void Browser::DrawCard(const TableEntry& t, float x, float y, bool selected)
{
   SDL_Texture* const cover = GetCover(t.cover);
   const float fade = cover ? Limit(static_cast<float>(m_now - m_covers[t.cover].loaded) / 250.f, 0.f, 1.f) : 0.f;
   if (fade < 1.f)
      Box(x, y, CARD_W, CARD_H, CARD);
   if (cover)
   {
      SDL_SetTextureAlphaModFloat(cover, fade);
      const SDL_FRect dst { x, y, CARD_W, CARD_H };
      SDL_RenderTexture(m_renderer, cover, nullptr, &dst);
   }
   else
   {
      const std::vector<std::string> lines = Wrap(Font::Body, t.title, CARD_W - 56.f, 3);
      float ty = y + CARD_H / 2.f - static_cast<float>(lines.size()) * 18.f;
      for (const std::string& line : lines)
      {
         Text(Font::Body, line, x + CARD_W / 2.f, ty, SOFT, 1.f, 0.5f);
         ty += 36.f;
      }
   }
   if (t.favorite)
   {
      Pill(x + CARD_W - 46.f, y + 12.f, 34.f, 34.f, BACK, 0.8f);
      // A star: ten points around the middle, the softer one behind smooths its edge
      for (const float size : { 12.4f, 11.6f })
      {
         const SDL_FColor color { ACCENT.r / 255.f, ACCENT.g / 255.f, ACCENT.b / 255.f, size > 12.f ? 0.45f : 1.f };
         SDL_Vertex star[11] = {};
         int fan[30];
         for (int i = 0; i < 11; i++)
         {
            const float r = i == 10 ? 0.f : (i & 1) ? size * 0.45f : size;
            const float a = static_cast<float>(i) * 0.6283185f - 1.5707963f;
            star[i].position = { x + CARD_W - 29.f + r * cosf(a), y + 29.5f + r * sinf(a) };
            star[i].color = color;
         }
         for (int i = 0; i < 10; i++)
         {
            fan[i * 3] = 10;
            fan[i * 3 + 1] = i;
            fan[i * 3 + 2] = (i + 1) % 10;
         }
         SDL_RenderGeometry(m_renderer, nullptr, star, 11, fan, 30);
      }
   }
   Text(Font::Small, Fit(Font::Small, t.title, CARD_W - 8.f), x + 4.f, y + CARD_H + 12.f, selected ? WHITE : SOFT);
}

void Browser::DrawGrid()
{
   const int row = m_selected / COLUMNS;
   const float view = GRID_BOTTOM - GRID_TOP;
   const float rows = static_cast<float>((static_cast<int>(m_list.size()) + COLUMNS - 1) / COLUMNS);
   const float wanted = Limit(static_cast<float>(row - 1) * ROW_H, 0.f, fmaxf(rows * ROW_H - view, 0.f));
   m_scroll += (wanted - m_scroll) * (1.f - expf(-m_dt * 14.f));
   if (fabsf(wanted - m_scroll) < 0.5f)
      m_scroll = wanted;
   const float fx = static_cast<float>(m_selected % COLUMNS) * (CARD_W + CARD_GAP), fy = static_cast<float>(row) * ROW_H;
   if (!m_focusReady)
   {
      m_scroll = wanted;
      m_focusX = fx;
      m_focusY = fy;
      m_focusReady = true;
   }
   const float ease = 1.f - expf(-m_dt * 24.f);
   m_focusX += (fx - m_focusX) * ease;
   m_focusY += (fy - m_focusY) * ease;

   const SDL_Rect clip { static_cast<int>(MARGIN) - 12, static_cast<int>(GRID_TOP) - 12, static_cast<int>(3.f * CARD_W + 2.f * CARD_GAP) + 24, static_cast<int>(view) + 12 };
   SDL_SetRenderClipRect(m_renderer, &clip);
   for (int i = 0; i < static_cast<int>(m_list.size()); i++)
   {
      const float y = GRID_TOP + static_cast<float>(i / COLUMNS) * ROW_H - m_scroll;
      if (y < GRID_BOTTOM && y + ROW_H > GRID_TOP - 12.f)
         DrawCard(m_list[i], MARGIN + static_cast<float>(i % COLUMNS) * (CARD_W + CARD_GAP), y, i == m_selected);
   }
   Outline(MARGIN + m_focusX - 8.f, GRID_TOP + m_focusY - m_scroll - 8.f, CARD_W + 16.f, CARD_H + 16.f, ACCENT);
   SDL_SetRenderClipRect(m_renderer, nullptr);
}

void Browser::DrawPanel()
{
   const TableEntry& t = m_list[m_selected];
   Box(PANEL_X - 24.f, GRID_TOP - 8.f, PANEL_W + 48.f, GRID_BOTTOM - GRID_TOP, PANEL, 0.78f);
   const float top = GRID_TOP + 16.f, coverH = PANEL_W * 9.f / 16.f;
   if (SDL_Texture* const cover = GetCover(t.cover); cover)
   {
      SDL_SetTextureAlphaModFloat(cover, 1.f);
      const SDL_FRect dst { PANEL_X, top, PANEL_W, coverH };
      SDL_RenderTexture(m_renderer, cover, nullptr, &dst);
   }
   else
   {
      Box(PANEL_X, top, PANEL_W, coverH, CARD);
      Text(Font::Body, "No Picture Yet", PANEL_X + PANEL_W / 2.f, top + coverH / 2.f - 38.f, SOFT, 1.f, 0.5f);
      Text(Font::Small, "Play this table and its picture shows here.", PANEL_X + PANEL_W / 2.f, top + coverH / 2.f + 4.f, DIM, 1.f, 0.5f);
   }
   float y = top + coverH + 20.f;
   for (const std::string& line : Wrap(Font::Heading, t.title, PANEL_W, 2))
   {
      Text(Font::Heading, line, PANEL_X, y, WHITE);
      y += 42.f;
   }
   y += 14.f;
   const auto row = [this, &y](const std::string& label, const std::string& value, Color color)
   {
      if (value.empty())
         return;
      Text(Font::Small, label, PANEL_X, y, DIM);
      Text(Font::Small, Fit(Font::Small, value, PANEL_W - 120.f), PANEL_X + 120.f, y, color);
      y += 37.f;
   };
   row("Author", t.author, SOFT);
   row("Version", t.version, SOFT);
   if (t.unreadable)
      row("File", "Cannot Be Read", WARN);
   else if (t.described)
   {
      if (m_romKnownFor != t.path + t.rom)
      {
         m_romKnownFor = t.path + t.rom;
         m_romKnown = m_library.CheckRom(t.path, t.rom);
      }
      if (!m_romKnown.needed)
         row("ROM", "Not Needed", SOFT);
      else if (m_romKnown.present)
         row("ROM", "Ready", GOOD);
      else
         row("ROM", t.rom + ".zip Missing", WARN);
   }
   if (t.lastPlayed != 0)
   {
      const int64_t days = (static_cast<int64_t>(time(nullptr)) - t.lastPlayed) / 86400;
      row("Played", days <= 0 ? "Today" : days == 1 ? "Yesterday" : std::to_string(days) + " Days Ago", SOFT);
   }
   row("Size", std::to_string(t.size / (1024 * 1024) + 1) + " MB", SOFT);
   row("Folder", m_library.IsInApp(t.path) ? "On This Xbox" : PathToUTF8(PathFromUTF8(t.path).parent_path()), SOFT);
}

void Browser::DrawEmpty()
{
   float y = 440.f;
   const auto line = [this, &y](Font font, const std::string& text, Color color, float step)
   {
      Text(font, text, W / 2.f, y, color, 1.f, 0.5f);
      y += step;
   };
   if (!m_all.empty())
   {
      if (!m_search.empty())
         line(Font::Heading, "No Table Matches \"" + m_search + "\"", WHITE, 60.f);
      else if (m_tab == 1)
      {
         line(Font::Heading, "No Favorites Yet", WHITE, 60.f);
         line(Font::Body, "Press Y on a table to keep it here.", SOFT, 40.f);
      }
      else
      {
         line(Font::Heading, "Nothing Played Yet", WHITE, 60.f);
         line(Font::Body, "Tables you play show up here, newest first.", SOFT, 40.f);
      }
      return;
   }
   if (m_library.IsScanning())
   {
      line(Font::Heading, "Looking For Tables", WHITE, 60.f);
      line(Font::Body, "Searching your drives. The first time can take a moment.", SOFT, 40.f);
      return;
   }
   constexpr float w = 1040.f, left = (W - w) / 2.f;
   Box(left, 290.f, w, 500.f, PANEL, 0.85f);
   Text(Font::Heading, "No Tables Found", left + 64.f, 338.f, WHITE);
   static const char* const steps[] = { "Make a folder named Pinball on your USB drive.", "Put your tables in it. They are .vpx files.", "Put ROM zips in Pinball\\pinmame\\roms. Keep them zipped.",
      "Plug the drive in and open this app again." };
   y = 418.f;
   for (int i = 0; i < 4; i++)
   {
      Pill(left + 64.f, y, 40.f, 40.f, ACCENT);
      Text(Font::Glyph, std::to_string(i + 1), left + 84.f, y + 5.f, WHITE, 1.f, 0.5f);
      Text(Font::Body, steps[i], left + 128.f, y + 1.f, SOFT);
      y += 62.f;
   }
   if (const int zips = m_library.GetZipCount(); zips > 0)
      Text(Font::Body, "Found " + std::to_string(zips) + (zips == 1 ? " large zip file. " : " large zip files. ") + "Unzip tables before you copy them.", left + 64.f, y + 24.f, WARN);
   else
      Text(Font::Small, "A small test table comes with the app, to try the controls.", left + 64.f, y + 26.f, DIM);
}

float Browser::DrawHint(char glyph, const std::string& text, float x, float y)
{
   const Color color = glyph == 'A' ? Color { 107, 190, 69 } : glyph == 'B' ? Color { 226, 72, 66 } : glyph == 'X' ? Color { 60, 140, 230 } : Color { 240, 190, 50 };
   Pill(x, y, 36.f, 36.f, color);
   Text(Font::Glyph, std::string(1, glyph), x + 18.f, y + 4.f, BACK, 1.f, 0.5f);
   Text(Font::Small, text, x + 48.f, y + 2.f, WHITE);
   return x + 48.f + TextWidth(Font::Small, text) + 44.f;
}

void Browser::DrawFooter()
{
   constexpr float y = 1000.f;
   float x = MARGIN;
   if (m_selected < static_cast<int>(m_list.size()))
   {
      x = DrawHint('A', "Play", x, y);
      x = DrawHint('Y', m_list[m_selected].favorite ? "Remove Favorite" : "Add Favorite", x, y);
   }
   else if (m_all.empty() && !m_library.IsScanning())
      x = DrawHint('A', "Play Test Table", x, y);
   if (!m_all.empty())
      x = DrawHint('X', "Search", x, y);
   DrawHint('B', m_search.empty() ? "Exit" : "Clear Search", x, y);
   Text(Font::Small, "Xbox App by Skitzelles", 1920.f - MARGIN, y + 5.f, DIM, 1.f, 1.f);
}

void Browser::DrawSearch()
{
   Shade();
   constexpr float KEY = 76.f, GAP = 10.f, w = 10.f * KEY + 9.f * GAP + 96.f, h = 620.f, x = (W - w) / 2.f, y = (H - h) / 2.f;
   Box(x, y, w, h, PANEL);
   Text(Font::Heading, "Search", x + 48.f, y + 32.f, WHITE);
   Text(Font::Small, std::to_string(m_list.size()) + (m_list.size() == 1 ? " Match" : " Matches"), x + w - 48.f, y + 42.f, SOFT, 1.f, 1.f);
   Box(x + 48.f, y + 92.f, w - 96.f, 64.f, CARD);
   Text(Font::Body, m_search.empty() ? "Table Or Author" : m_search, x + 72.f, y + 106.f, m_search.empty() ? DIM : WHITE);
   for (int r = 0; r < 4; r++)
      for (int c = 0; KEY_ROWS[r][c]; c++)
      {
         const float kx = x + 48.f + static_cast<float>(c) * (KEY + GAP), ky = y + 180.f + static_cast<float>(r) * (KEY + GAP);
         Box(kx, ky, KEY, KEY, r == m_keyY && c == m_keyX ? ACCENT : CARD);
         Text(Font::Body, std::string(1, KEY_ROWS[r][c]), kx + KEY / 2.f, ky + 20.f, WHITE, 1.f, 0.5f);
      }
   constexpr float hy = y + h - 68.f;
   float hx = DrawHint('A', "Type", x + 48.f, hy);
   hx = DrawHint('X', "Delete", hx, hy);
   hx = DrawHint('Y', "Space", hx, hy);
   DrawHint('B', "Done", hx, hy);
}

void Browser::DrawDialog(const std::string& title, const Lines& lines, const std::string& yes, const std::string& no)
{
   Shade();
   constexpr float w = 980.f, x = (W - w) / 2.f;
   Lines wrapped;
   for (const auto& [text, color] : lines)
      for (const std::string& l : Wrap(Font::Body, text, w - 112.f, 3))
         wrapped.emplace_back(l, color);
   const float h = 196.f + static_cast<float>(wrapped.size()) * 42.f + (wrapped.empty() ? 0.f : 24.f);
   const float y = (H - h) / 2.f;
   Box(x, y, w, h, PANEL);
   Text(Font::Heading, Fit(Font::Heading, title, w - 112.f), x + 56.f, y + 42.f, WHITE);
   float ty = y + 106.f;
   for (const auto& [text, color] : wrapped)
   {
      Text(Font::Body, text, x + 56.f, ty, color);
      ty += 42.f;
   }
   const float hx = DrawHint('A', yes, x + 56.f, y + h - 78.f);
   DrawHint('B', no, hx, y + h - 78.f);
}

void Browser::DrawLoading(const std::string& title)
{
   DrawBackground();
   Text(Font::Title, Fit(Font::Title, title, W - 2.f * MARGIN), W / 2.f, 470.f, WHITE, 1.f, 0.5f);
   Text(Font::Body, "Loading Table", W / 2.f, 544.f, SOFT, 1.f, 0.5f);
   SDL_RenderPresent(m_renderer);
}

void Browser::Draw()
{
   m_coverLoaded = false;
   DrawBackground();
   if (m_screen != Screen::MissingRom || !m_all.empty()) // (a table started from outside has no list behind the question)
   {
      DrawHeader();
      if (m_list.empty())
         DrawEmpty();
      else
      {
         DrawGrid();
         DrawPanel();
      }
      DrawFooter();
   }
   if (m_screen == Screen::Search)
      DrawSearch();
   else if (m_screen == Screen::Leave)
      DrawDialog("Exit Visual Pinball?", {}, "Exit", "Stay");
   else if (m_screen == Screen::MissingRom)
      DrawDialog("ROM Missing",
         { { m_chosen.title, SOFT }, { "File:  " + m_chosen.rom + ".zip", WHITE }, { "Put it next to the table:  " + PathToUTF8(PathFromUTF8(m_chosen.path).parent_path()), WHITE },
            { "Keep it zipped. Without it the table opens, but scores and lights stay off.", SOFT } },
         "Play Anyway", "Back");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Test: VPX_BROWSER_SCRIPT names a file of "wait <ms>", "key <name>" and "shot <file.png>" lines, done one after another
// (it goes on where it was when the list opens again after a table)
void Browser::RunTestScript()
{
   static std::vector<std::string> lines;
   static size_t next = 0;
   static bool read = false;
   if (!read)
   {
      read = true;
      if (const std::string file = GetTestSetting("VPX_BROWSER_SCRIPT"); !file.empty())
      {
         std::ifstream f(PathFromUTF8(file));
         for (std::string line; std::getline(f, line);)
            lines.push_back(trim_string(line));
      }
   }
   static uint64_t waitUntil = 0;
   if (next >= lines.size() || m_now < waitUntil)
      return;
   const std::string line = lines[next++];
   const size_t space = line.find(' ');
   const std::string what = line.substr(0, space), value = space == std::string::npos ? std::string() : line.substr(space + 1);
   if (what == "wait")
      waitUntil = m_now + static_cast<uint64_t>(atoi(value.c_str()));
   else if (what == "shot")
   {
      if (SDL_Surface* const s = SDL_RenderReadPixels(m_renderer, nullptr); s)
      {
         SDL_SavePNG(s, value.c_str());
         SDL_DestroySurface(s);
      }
   }
   else if (what == "key")
   {
      static const std::map<std::string, Key> keys { { "up", Key::Up }, { "down", Key::Down }, { "left", Key::Left }, { "right", Key::Right }, { "a", Key::A }, { "b", Key::B }, { "x", Key::X },
         { "y", Key::Y }, { "lb", Key::PrevTab }, { "rb", Key::NextTab }, { "lt", Key::PageUp }, { "rt", Key::PageDown } };
      if (const auto it = keys.find(value); it != keys.end())
         Press(it->second);
   }
}

void Browser::Step()
{
   m_now = SDL_GetTicks();
   m_dt = Limit(static_cast<float>(m_now - m_last) / 1000.f, 0.001f, 0.05f);
   m_last = m_now;
   OpenPads();
   SDL_Event e;
   while (SDL_PollEvent(&e))
      HandleEvent(e);
   if (!m_visible)
   {
      SDL_Delay(50);
      return;
   }
   if (std::exchange(m_deviceLost, false))
   {
      // The console took the graphics away: every picture is gone, so the list opens anew where it was
      SDL_Log("Table list: graphics device lost, opening again");
      Close();
      if (!Open())
      {
         m_done = true;
         return;
      }
   }
   RepeatKeys();
   if (m_screen != Screen::MissingRom)
      RefreshList();
   Draw();
   RunTestScript(); // (a picture is read before it is presented)
   SDL_RenderPresent(m_renderer);
}

std::string Browser::Run()
{
   m_tab = s_lastTab;
   RefreshList();
   for (size_t i = 0; i < m_list.size(); i++)
      if (m_list[i].path == s_lastPath)
         m_selected = static_cast<int>(i);
   while (!m_done)
      Step();
   if (!m_result.empty())
      DrawLoading(m_list.empty() ? "Test Table" : m_chosen.title);
   return m_result;
}

bool Browser::AskMissingRom(const TableEntry& table, const RomState& rom)
{
   m_chosen = table;
   m_chosenRom = rom;
   m_screen = Screen::MissingRom;
   while (!m_done && m_screen == Screen::MissingRom)
      Step();
   return !m_result.empty();
}

}

std::string GetPadReport()
{
   return std::exchange(s_padReport, {});
}

std::string RunTableBrowser(TableLibrary& library, const std::string& installDir)
{
   Browser browser(library, installDir);
   if (!browser.Open())
   {
      // No list without a window: the first table found plays, as before there was a list
      PLOGE << "Table browser: " << SDL_GetError();
      static bool played = false;
      if (std::exchange(played, true))
         return std::string(); // (once, or leaving the table would start it again without end)
      for (const TableEntry& t : library.GetTables())
         if (t.size != 0)
            return t.path;
      return installDir + "tables\\test000-default-table.vpx";
   }
   return browser.Run();
}

bool AskAboutMissingRom(TableLibrary& library, const std::string& installDir, const std::string& tablePath)
{
   TableEntry table;
   table.path = tablePath;
   if (!TableLibrary::Describe(table))
      return true;
   const RomState rom = library.CheckRom(table.path, table.rom);
   if (!rom.needed || rom.present)
      return true;
   Browser browser(library, installDir);
   return !browser.Open() || browser.AskMissingRom(table, rom);
}

}
