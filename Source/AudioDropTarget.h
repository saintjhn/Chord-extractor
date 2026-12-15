#pragma once
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <string>

// Deliver a copy of the path synchronously. The source retains its storage medium.
class AudioDropTarget final : public IDropTarget {
    LONG refs = 1;
    HWND editor;
    bool supported = false;
    static FORMATETC format() { return {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; }

  public:
    static constexpr UINT receive = WM_APP + 37;
    explicit AudioDropTarget(HWND window) : editor(window) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IDropTarget) return E_NOINTERFACE;
        *out = static_cast<IDropTarget *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        auto n = InterlockedDecrement(&refs);
        if (!n) delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject *data, DWORD keys, POINTL pt, DWORD *effect) override {
        auto fmt = format();
        supported = data && data->QueryGetData(&fmt) == S_OK;
        return DragOver(keys, pt, effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD *effect) override {
        *effect &= supported ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        supported = false;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject *data, DWORD, POINTL, DWORD *effect) override {
        const bool copy = (*effect & DROPEFFECT_COPY) != 0;
        *effect = DROPEFFECT_NONE;
        supported = false;
        auto fmt = format();
        STGMEDIUM medium{};
        if (!copy || !data || FAILED(data->GetData(&fmt, &medium))) return S_OK;
        if (medium.tymed == TYMED_HGLOBAL && medium.hGlobal &&
            SendMessageW(editor, receive, reinterpret_cast<WPARAM>(medium.hGlobal), 0))
            *effect = DROPEFFECT_COPY;
        ReleaseStgMedium(&medium);
        return S_OK;
    }
};
