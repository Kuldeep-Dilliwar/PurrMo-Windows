#include "cuda_optical_flow.cuh"
#include "cuda_dis_raw.h"

namespace purrmo {

namespace {

CudaFlowParams toRawFlowParams(SmoothnessPreset preset) {
    const auto info = smoothnessInfo(preset);
    CudaFlowParams params;
    params.maxFlowDimension = info.maxFlowDimension;
    params.pyramidLevels = info.pyramidLevels;
    params.patchRadius = info.patchRadius;
    params.iterationsPerLevel = info.iterationsPerLevel;
    params.smoothingPasses = info.smoothingPasses;
    return params;
}

} // namespace

CudaDeviceInfo probeCudaDevice() {
    const RawCudaDeviceInfo raw = probeCudaDeviceRaw();
    CudaDeviceInfo out;
    out.available = raw.available;
    out.deviceCount = raw.deviceCount;
    out.deviceName = QString::fromStdString(raw.deviceName);
    out.computeCapability = QString::fromStdString(raw.computeCapability);
    out.multiProcessorCount = raw.multiProcessorCount;
    out.totalVramMb = raw.totalVramMb;
    out.cudaRuntimeVersion = raw.cudaRuntimeVersion;
    out.cudaDriverVersion = raw.cudaDriverVersion;
    return out;
}

FlowField computeOpticalFlowCuda(
    const float *prevGray,
    const float *currGray,
    int frameWidth,
    int frameHeight,
    SmoothnessPreset preset) {
    FlowField flow;
    computeOpticalFlowCudaRaw(
        prevGray, currGray, frameWidth, frameHeight,
        toRawFlowParams(preset), flow.width, flow.height, flow.data);
    return flow;
}

struct CudaRenderEngine::Impl {
    std::unique_ptr<RawCudaRenderEngine> raw;
};

CudaRenderEngine::CudaRenderEngine(
    int workWidth,
    int workHeight,
    int targetWidth,
    int targetHeight,
    int rotationDegrees,
    bool useBt709,
    SmoothnessPreset preset)
    : m_impl(std::make_unique<Impl>()) {
    m_impl->raw = std::make_unique<RawCudaRenderEngine>(
        workWidth, workHeight, targetWidth, targetHeight,
        rotationDegrees, useBt709, toRawFlowParams(preset));
}

CudaRenderEngine::~CudaRenderEngine() = default;

bool CudaRenderEngine::isInitialized() const {
    return m_impl && m_impl->raw && m_impl->raw->isInitialized();
}

int CudaRenderEngine::baseFlowWidth() const {
    return (m_impl && m_impl->raw) ? m_impl->raw->baseFlowWidth() : 0;
}

int CudaRenderEngine::baseFlowHeight() const {
    return (m_impl && m_impl->raw) ? m_impl->raw->baseFlowHeight() : 0;
}

QString CudaRenderEngine::lastError() const {
    return (m_impl && m_impl->raw) ? QString::fromStdString(m_impl->raw->lastError()) : QString();
}

bool CudaRenderEngine::waitForExternalCudaStream(void *cuStreamOpaque) {
    return (m_impl && m_impl->raw) && m_impl->raw->waitForExternalCudaStream(cuStreamOpaque);
}

void *CudaRenderEngine::cudaStreamOpaque() const {
    return (m_impl && m_impl->raw) ? m_impl->raw->cudaStreamOpaque() : nullptr;
}

bool CudaRenderEngine::uploadFirstFrameFromCudaNv12(
    const uint8_t *d_srcY, int srcYStride,
    const uint8_t *d_srcUV, int srcUVStride,
    int srcW, int srcH, bool is10BitP010) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->uploadFirstFrameFromCudaNv12(d_srcY, srcYStride, d_srcUV, srcUVStride, srcW, srcH, is10BitP010);
}

bool CudaRenderEngine::advanceAndUploadFromCudaNv12(
    const uint8_t *d_srcY, int srcYStride,
    const uint8_t *d_srcUV, int srcUVStride,
    int srcW, int srcH, bool is10BitP010,
    bool computeFlow) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->advanceAndUploadFromCudaNv12(d_srcY, srcYStride, d_srcUV, srcUVStride, srcW, srcH, is10BitP010, computeFlow);
}

bool CudaRenderEngine::uploadFirstFrameFromHostYuv420P(
    const uint8_t *yPtr, int yStride,
    const uint8_t *uPtr, int uStride,
    const uint8_t *vPtr, int vStride,
    int srcW, int srcH) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->uploadFirstFrameFromHostYuv420P(yPtr, yStride, uPtr, uStride, vPtr, vStride, srcW, srcH);
}

bool CudaRenderEngine::advanceAndUploadFromHostYuv420P(
    const uint8_t *yPtr, int yStride,
    const uint8_t *uPtr, int uStride,
    const uint8_t *vPtr, int vStride,
    int srcW, int srcH,
    bool computeFlow) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->advanceAndUploadFromHostYuv420P(yPtr, yStride, uPtr, uStride, vPtr, vStride, srcW, srcH, computeFlow);
}

bool CudaRenderEngine::uploadFirstFrameFromHostNv12(
    const uint8_t *yPtr, int yStride,
    const uint8_t *uvPtr, int uvStride,
    int srcW, int srcH) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->uploadFirstFrameFromHostNv12(yPtr, yStride, uvPtr, uvStride, srcW, srcH);
}

bool CudaRenderEngine::advanceAndUploadFromHostNv12(
    const uint8_t *yPtr, int yStride,
    const uint8_t *uvPtr, int uvStride,
    int srcW, int srcH,
    bool computeFlow) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->advanceAndUploadFromHostNv12(yPtr, yStride, uvPtr, uvStride, srcW, srcH, computeFlow);
}

bool CudaRenderEngine::warpFrameToCudaNv12(
    float t,
    uint8_t *d_dstY, int dstYStride,
    uint8_t *d_dstUV, int dstUVStride) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->warpFrameToCudaNv12(t, d_dstY, dstYStride, d_dstUV, dstUVStride);
}

bool CudaRenderEngine::warpFrameToCudaNv12Async(
    float t,
    uint8_t *d_dstY, int dstYStride,
    uint8_t *d_dstUV, int dstUVStride,
    void *consumerCudaStreamOpaque) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->warpFrameToCudaNv12Async(
               t, d_dstY, dstYStride, d_dstUV, dstUVStride, consumerCudaStreamOpaque);
}

bool CudaRenderEngine::warpFrameToHostNv12(
    float t,
    uint8_t *dstY, int dstYStride,
    uint8_t *dstUV, int dstUVStride) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->warpFrameToHostNv12(t, dstY, dstYStride, dstUV, dstUVStride);
}

bool CudaRenderEngine::warpFrameToHostYuv420P(
    float t,
    uint8_t *dstY, int dstYStride,
    uint8_t *dstU, int dstUStride,
    uint8_t *dstV, int dstVStride) {
    return (m_impl && m_impl->raw) &&
           m_impl->raw->warpFrameToHostYuv420P(t, dstY, dstYStride, dstU, dstUStride, dstV, dstVStride);
}

} // namespace purrmo
