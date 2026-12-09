#pragma once
#include <windows.h>

class Overlay {
public:
    bool Init();
    void Shutdown();
    void Render();
    void SetVisible(bool v);

private:
    HWND  m_hwnd = nullptr;
    bool  m_ok = false;
    bool  m_visible = true;
    int   m_w = 0, m_h = 0;
    void* m_swap = nullptr;
    void* m_dev = nullptr;
    void* m_ctx = nullptr;
    void* m_rtv = nullptr;
    bool  CreateDevice();
    void  DestroyDevice();
    void  FitToGame();
};