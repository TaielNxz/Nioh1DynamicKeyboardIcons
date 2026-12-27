#include "HudBindings.h"

#include <MinHook.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <atomic>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

using Microsoft::WRL::ComPtr;
using nioh::icons::HudTiles;
using nioh::icons::hud::Event;
using nioh::icons::hud::EventKind;

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

std::atomic<std::uint8_t> gRevision{1};
std::atomic<int> gFirstCallCount{0};
std::atomic<int> gFirstT70Count{0};
std::atomic<int> gFirstReplacedCount{0};

std::optional<HudTiles> readTestTiles() {
    const auto base = gRevision.load(std::memory_order_acquire);
    HudTiles tiles{};
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        tiles[i] = static_cast<std::uint8_t>(base + i);
    }
    return tiles;
}

void recordEvent(const Event& ev) noexcept {
    switch (ev.kind) {
    case EventKind::FirstCall: ++gFirstCallCount; break;
    case EventKind::FirstT70: ++gFirstT70Count; break;
    case EventKind::FirstReplaced: ++gFirstReplacedCount; break;
    }
}

ComPtr<ID3D11ShaderResourceView> makeTextureSrv(ID3D11Device* device, UINT width, UINT height) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> texture;
    require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &texture)), "CreateTexture2D failed");
    ComPtr<ID3D11ShaderResourceView> srv;
    require(SUCCEEDED(device->CreateShaderResourceView(texture.Get(), nullptr, &srv)),
            "CreateShaderResourceView failed");
    return srv;
}

HudTiles readBack8x1(ID3D11Device* device, ID3D11DeviceContext* immediate,
                     ID3D11ShaderResourceView* srv) {
    require(srv != nullptr, "Expected non-null bound SRV");
    ComPtr<ID3D11Resource> resource;
    srv->GetResource(&resource);
    ComPtr<ID3D11Texture2D> texture;
    require(resource && SUCCEEDED(resource.As(&texture)), "Expected Texture2D resource");
    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    require(desc.Width == static_cast<UINT>(HudTiles{}.size()) && desc.Height == 1 &&
                desc.Format == DXGI_FORMAT_R8_UNORM,
            "Expected 17x1 R8_UNORM HUD binding texture");

    D3D11_TEXTURE2D_DESC stagingDesc = desc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    require(SUCCEEDED(device->CreateTexture2D(&stagingDesc, nullptr, &staging)),
            "CreateTexture2D staging failed");
    immediate->CopyResource(staging.Get(), texture.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    require(SUCCEEDED(immediate->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Map failed");
    HudTiles out{};
    std::memcpy(out.data(), mapped.pData, out.size());
    immediate->Unmap(staging.Get(), 0);
    return out;
}

// D3D11 releases private data interfaces when the object that holds them is destroyed.
class DestructionProbe final : public IUnknown {
public:
    explicit DestructionProbe(std::atomic<bool>& destroyed) : destroyed_(destroyed) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** object) override {
        if (!object) return E_POINTER;
        *object = id == __uuidof(IUnknown) ? this : nullptr;
        if (!*object) return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --references_;
        if (!remaining) {
            destroyed_ = true;
            delete this;
        }
        return remaining;
    }

private:
    ~DestructionProbe() = default;
    std::atomic<ULONG> references_{1};
    std::atomic<bool>& destroyed_;
};

void exerciseDriver(D3D_DRIVER_TYPE driver, const std::string& label, bool required) {
    ComPtr<ID3D11Device> probeDevice;
    ComPtr<ID3D11DeviceContext> probeImmediate;
    constexpr D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0};
    if (FAILED(D3D11CreateDevice(nullptr, driver, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
                                 &probeDevice, nullptr, &probeImmediate))) {
        require(!required, label + ": D3D11CreateDevice failed");
        return;
    }
    probeImmediate.Reset();
    probeDevice.Reset();

    gRevision.store(1, std::memory_order_release);
    gFirstCallCount.store(0, std::memory_order_relaxed);
    gFirstT70Count.store(0, std::memory_order_relaxed);
    gFirstReplacedCount.store(0, std::memory_order_relaxed);

    const auto status = nioh::icons::hud::install(readTestTiles, driver, recordEvent);
    require(status.immediate, label + ": immediate context HUD hook failed to install");
    require(status.multithreaded, label + ": multithreaded immediate HUD hook failed to install");
    require(status.deferred, label + ": deferred context HUD hook failed to install");

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> immediate;
    require(SUCCEEDED(D3D11CreateDevice(nullptr, driver, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
                                        &device, nullptr, &immediate)),
            label + ": test D3D11CreateDevice failed");

    const auto marker = makeTextureSrv(device.Get(), 768, 480);
    const auto other = makeTextureSrv(device.Get(), 64, 64);

    // 1. Immediate context (mt=FALSE) single-slot t70 marker replacement.
    ID3D11ShaderResourceView* markerPtr = marker.Get();
    immediate->PSSetShaderResources(70, 1, &markerPtr);
    ComPtr<ID3D11ShaderResourceView> bound;
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() != marker.Get(), label + ": immediate t70 marker was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), bound.Get()) == *readTestTiles(),
            label + ": immediate t70 bytes did not match revision 1");
    require(gFirstCallCount.load() == 1 && gFirstT70Count.load() == 1 &&
                gFirstReplacedCount.load() == 1,
            label + ": expected one-shot HUD telemetry events");

    // 2. Non-marker texture at t70 must pass through untouched.
    ID3D11ShaderResourceView* otherPtr = other.Get();
    immediate->PSSetShaderResources(70, 1, &otherPtr);
    bound.Reset();
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() == other.Get(),
            label + ": non-marker texture at t70 should pass through unchanged");

    // 3. Range call setting t69 (atlas) and t70 (marker) together must only replace t70.
    ID3D11ShaderResourceView* pair[2]{marker.Get(), marker.Get()};
    immediate->PSSetShaderResources(69, 2, pair);
    ComPtr<ID3D11ShaderResourceView> boundPair[2];
    immediate->PSGetShaderResources(69, 2, &boundPair[0]);
    require(boundPair[0].Get() == marker.Get(), label + ": slot t69 atlas should remain untouched");
    require(boundPair[1].Get() != marker.Get(),
            label + ": slot t70 marker in range call was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), boundPair[1].Get()) == *readTestTiles(),
            label + ": range t70 bytes did not match");

    // 4. Multithread-protected immediate context (both entry thunk AND steady-state vtable!).
    ComPtr<ID3D10Multithread> multithread;
    require(SUCCEEDED(immediate.As(&multithread)), label + ": QI ID3D10Multithread failed");
    multithread->SetMultithreadProtected(TRUE);
    gRevision.store(10, std::memory_order_release);
    Sleep(120);
    // First call hits mt=TRUE entry thunk; second call hits mt=TRUE steady-state vtable.
    immediate->PSSetShaderResources(70, 1, &markerPtr);
    bound.Reset();
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() != marker.Get(), label + ": mt=TRUE entry t70 marker was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), bound.Get()) == *readTestTiles(),
            label + ": mt=TRUE entry t70 bytes did not match revision 10");

    gRevision.store(15, std::memory_order_release);
    Sleep(120);
    immediate->PSSetShaderResources(70, 1, &markerPtr);
    bound.Reset();
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() != marker.Get(), label + ": mt=TRUE steady t70 marker was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), bound.Get()) == *readTestTiles(),
            label + ": mt=TRUE steady t70 bytes did not match revision 15");

    // Transition back to mt=FALSE (hits mt=FALSE entry thunk, then returns to steady-state).
    multithread->SetMultithreadProtected(FALSE);
    gRevision.store(18, std::memory_order_release);
    Sleep(120);
    immediate->PSSetShaderResources(70, 1, &markerPtr);
    bound.Reset();
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() != marker.Get(), label + ": mt=FALSE entry t70 marker was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), bound.Get()) == *readTestTiles(),
            label + ": mt=FALSE entry t70 bytes did not match revision 18");

    // 5. Deferred context t70 marker replacement + command list execution.
    ComPtr<ID3D11DeviceContext> deferred;
    require(SUCCEEDED(device->CreateDeferredContext(0, &deferred)),
            label + ": CreateDeferredContext failed");
    gRevision.store(20, std::memory_order_release);
    Sleep(120);
    deferred->PSSetShaderResources(70, 1, &markerPtr);
    ComPtr<ID3D11ShaderResourceView> deferredBound;
    deferred->PSGetShaderResources(70, 1, &deferredBound);
    require(deferredBound.Get() != marker.Get(), label + ": deferred t70 marker was not replaced");
    require(readBack8x1(device.Get(), immediate.Get(), deferredBound.Get()) == *readTestTiles(),
            label + ": deferred t70 bytes did not match revision 20");

    ComPtr<ID3D11CommandList> cmdList;
    require(SUCCEEDED(deferred->FinishCommandList(TRUE, &cmdList)),
            label + ": FinishCommandList failed");
    immediate->PSSetShaderResources(70, 1, &otherPtr);
    immediate->ExecuteCommandList(cmdList.Get(), TRUE);
    bound.Reset();
    immediate->PSGetShaderResources(70, 1, &bound);
    require(bound.Get() == other.Get(),
            label + ": ExecuteCommandList(RestoreContextState=TRUE) did not restore state");

    // 6. Worker thread using a deferred context immediately shares the cached Nx1 SRV.
    ComPtr<ID3D11ShaderResourceView> workerBound;
    std::thread worker([&]() {
        deferred->PSSetShaderResources(70, 1, &markerPtr);
        deferred->PSGetShaderResources(70, 1, &workerBound);
    });
    worker.join();
    require(workerBound.Get() == deferredBound.Get(),
            label + ": worker thread deferred context did not reuse shared HUD SRV");

    // 7. A resolved view must outlive a refresh performed before the caller binds it.
    constexpr GUID probeId{0x5d0c4f1e, 0x7a52, 0x4c1b, {0x9b, 0x3e, 0x21, 0x64, 0x0a, 0x8f, 0x5c, 0x77}};
    std::atomic<bool> destroyed{false};
    auto& table = nioh::icons::hud::sharedTable();
    gRevision.store(30, std::memory_order_release);
    Sleep(120);
    {
        const auto held = table.resolve(marker.Get());
        ComPtr<IUnknown> probe;
        probe.Attach(new DestructionProbe(destroyed));
        require(SUCCEEDED(held->SetPrivateDataInterface(probeId, probe.Get())),
                label + ": could not attach the lifetime probe");
        probe.Reset();
        gRevision.store(31, std::memory_order_release);
        Sleep(120);
        const auto refreshed = table.resolve(marker.Get());
        immediate->Flush();
        require(refreshed != held, label + ": the HUD view was not refreshed");
        require(!destroyed.load(), label + ": a refresh destroyed a view that was still in use");
    }
    immediate->Flush();
    require(destroyed.load(), label + ": the replaced HUD view was leaked");

    require(nioh::icons::hud::uninstall(), label + ": HUD hooks could not be removed");
}

void runTests() {
    require(MH_Initialize() == MH_OK, "MH_Initialize failed");
    exerciseDriver(D3D_DRIVER_TYPE_WARP, "WARP", true);
    exerciseDriver(D3D_DRIVER_TYPE_HARDWARE, "HARDWARE", false);
    MH_Uninitialize();
}

}

int main() {
    try {
        runTests();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "HudBindingsTest: " << error.what() << '\n';
        return 1;
    }
}
