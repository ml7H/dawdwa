#include "capture.hpp"
#include "config.hpp"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <iostream>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

// Variáveis de hardware globais
ID3D11Device* g_Device = nullptr;
ID3D11DeviceContext* g_Context = nullptr;
IDXGIOutputDuplication* g_DeskDupl = nullptr;
ID3D11Texture2D* g_StagingTex = nullptr; // Textura de apoio para leitura da CPU

bool ScreenCapture::Init() {
    // 1. Criar o Device D3D11
    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &featureLevel, 1, D3D11_SDK_VERSION, &g_Device, nullptr, &g_Context);
    if (FAILED(hr)) {
        std::cerr << "[Capture] Erro ao criar D3D11 Device" << std::endl;
        return false;
    }

    // 2. Obter a interface DXGI
    IDXGIDevice* dxgiDevice = nullptr;
    hr = g_Device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);
    if (FAILED(hr) || !dxgiDevice) return false;
    
    IDXGIAdapter* dxgiAdapter = nullptr;
    hr = dxgiDevice->GetAdapter(&dxgiAdapter);
    if (FAILED(hr) || !dxgiAdapter) {
        dxgiDevice->Release();
        return false;
    }
    
    IDXGIOutput* dxgiOutput = nullptr;
    hr = dxgiAdapter->EnumOutputs(0, &dxgiOutput);
    if (FAILED(hr) || !dxgiOutput) {
        dxgiAdapter->Release();
        dxgiDevice->Release();
        return false;
    }
    
    IDXGIOutput1* dxgiOutput1 = nullptr;
    hr = dxgiOutput->QueryInterface(__uuidof(IDXGIOutput1), (void**)&dxgiOutput1);
    if (FAILED(hr) || !dxgiOutput1) {
        dxgiOutput->Release();
        dxgiAdapter->Release();
        dxgiDevice->Release();
        return false;
    }

    // 3. Ativar a Duplicação de Desktop
    hr = dxgiOutput1->DuplicateOutput(g_Device, &g_DeskDupl);
    if (FAILED(hr)) {
        std::cerr << "[Capture] Erro ao ativar Desktop Duplication. Use Janela Sem Bordas." << std::endl;
        dxgiOutput1->Release();
        dxgiOutput->Release();
        dxgiAdapter->Release();
        dxgiDevice->Release();
        return false;
    }

    // Limpeza de interfaces temporárias
    dxgiOutput1->Release();
    dxgiOutput->Release();
    dxgiAdapter->Release();
    dxgiDevice->Release();

    std::cout << "[Capture] DXGI Inicializado com sucesso." << std::endl;
    return true;
}

void ScreenCapture::CaptureFrame(unsigned char* buffer, int width, int height) {
    if (!g_DeskDupl || !g_Context || !g_Device || !buffer || width <= 0 || height <= 0) return;

    IDXGIResource* screenResource = nullptr;
    DXGI_OUTDUPL_FRAME_INFO frameInfo; // Tipo correto da API

    // Tenta adquirir o frame
    HRESULT hr = g_DeskDupl->AcquireNextFrame(0, &frameInfo, &screenResource);
    if (FAILED(hr) || !screenResource) {
        if (SUCCEEDED(hr)) g_DeskDupl->ReleaseFrame();
        return;
    }

    ID3D11Texture2D* tex = nullptr;
    hr = screenResource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex);
    if (FAILED(hr) || !tex) {
        screenResource->Release();
        g_DeskDupl->ReleaseFrame();
        return;
    }
    D3D11_TEXTURE2D_DESC desc;
    tex->GetDesc(&desc);

    // --- Lógica de Textura Staging ---
    if (!g_StagingTex) {
        D3D11_TEXTURE2D_DESC stagingDesc = desc;
        stagingDesc.Usage = D3D11_USAGE_STAGING;
        stagingDesc.BindFlags = 0;
        stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        stagingDesc.MiscFlags = 0;

        hr = g_Device->CreateTexture2D(&stagingDesc, nullptr, &g_StagingTex);
        if (FAILED(hr) || !g_StagingTex) {
            tex->Release();
            screenResource->Release();
            g_DeskDupl->ReleaseFrame();
            return;
        }
    }

    // Copia o recurso da GPU para a Staging Texture
    g_Context->CopyResource(g_StagingTex, tex);

    D3D11_MAPPED_SUBRESOURCE mapped;
    if (SUCCEEDED(g_Context->Map(g_StagingTex, 0, D3D11_MAP_READ, 0, &mapped))) {
        
        int screenWidth = desc.Width;
        int screenHeight = desc.Height;

        // Centraliza o FOV na tela cheia
        int startX = (screenWidth / 2) - (width / 2);
        int startY = (screenHeight / 2) - (height / 2);

        if (startX < 0) startX = 0;
        if (startY < 0) startY = 0;
        if (startX + width > screenWidth) startX = screenWidth - width;
        if (startY + height > screenHeight) startY = screenHeight - height;

        for (int y = 0; y < height; y++) {
            // CORREÇÃO AQUI: mapped.RowPitch em vez de desc.Pitch
            unsigned char* row = (unsigned char*)mapped.pData + ((startY + y) * mapped.RowPitch);
            
            for (int x = 0; x < width; x++) {
                int pixelPos = (y * width + x) * 4; 
                int srcPos = ((startX + x) * 4);     
                
                // Conversão BGRA -> RGBA
                buffer[pixelPos]     = row[srcPos + 2]; // R
                buffer[pixelPos + 1] = row[srcPos + 1]; // G
                buffer[pixelPos + 2] = row[srcPos];     // B
                buffer[pixelPos + 3] = 255;             // A
            }
        }
        g_Context->Unmap(g_StagingTex, 0);
    }

    tex->Release();
    screenResource->Release();
    g_DeskDupl->ReleaseFrame();
}
