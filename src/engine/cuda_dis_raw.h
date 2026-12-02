#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace purrmo {

struct CudaFlowParams {
    int maxFlowDimension = 416;
    int pyramidLevels = 4;
    int patchRadius = 4;
    int iterationsPerLevel = 3;
    int smoothingPasses = 2;
};

struct RawCudaDeviceInfo {
    bool available = false;
    int deviceCount = 0;
    std::string deviceName;
    std::string computeCapability;
    int multiProcessorCount = 0;
    int totalVramMb = 0;
    int cudaRuntimeVersion = 0;
    int cudaDriverVersion = 0;
};

RawCudaDeviceInfo probeCudaDeviceRaw();

bool computeOpticalFlowCudaRaw(
    const float *prevGray,
    const float *currGray,
    int frameWidth,
    int frameHeight,
    const CudaFlowParams &params,
    int &outWidth,
    int &outHeight,
    std::vector<float> &outFlowXY);

class RawCudaRenderEngine {
public:
    RawCudaRenderEngine(
        int workWidth,
        int workHeight,
        int targetWidth,
        int targetHeight,
        int rotationDegrees,
        bool useBt709,
        const CudaFlowParams &params);
    ~RawCudaRenderEngine();

    RawCudaRenderEngine(const RawCudaRenderEngine &) = delete;
    RawCudaRenderEngine &operator=(const RawCudaRenderEngine &) = delete;

    bool isInitialized() const;
    int baseFlowWidth() const;
    int baseFlowHeight() const;
    std::string lastError() const;
    bool waitForExternalCudaStream(void *cuStreamOpaque);
    void *cudaStreamOpaque() const;

    bool uploadFirstFrameFromCudaNv12(
        const uint8_t *d_srcY, int srcYStride,
        const uint8_t *d_srcUV, int srcUVStride,
        int srcW, int srcH, bool is10BitP010);

    bool advanceAndUploadFromCudaNv12(
        const uint8_t *d_srcY, int srcYStride,
        const uint8_t *d_srcUV, int srcUVStride,
        int srcW, int srcH, bool is10BitP010,
        bool computeFlow);

    bool uploadFirstFrameFromHostYuv420P(
        const uint8_t *yPtr, int yStride,
        const uint8_t *uPtr, int uStride,
        const uint8_t *vPtr, int vStride,
        int srcW, int srcH);

    bool advanceAndUploadFromHostYuv420P(
        const uint8_t *yPtr, int yStride,
        const uint8_t *uPtr, int uStride,
        const uint8_t *vPtr, int vStride,
        int srcW, int srcH,
        bool computeFlow);

    bool uploadFirstFrameFromHostNv12(
        const uint8_t *yPtr, int yStride,
        const uint8_t *uvPtr, int uvStride,
        int srcW, int srcH);

    bool advanceAndUploadFromHostNv12(
        const uint8_t *yPtr, int yStride,
        const uint8_t *uvPtr, int uvStride,
        int srcW, int srcH,
        bool computeFlow);

    bool warpFrameToCudaNv12(
        float t,
        uint8_t *d_dstY, int dstYStride,
        uint8_t *d_dstUV, int dstUVStride);

    bool warpFrameToCudaNv12Async(
        float t,
        uint8_t *d_dstY, int dstYStride,
        uint8_t *d_dstUV, int dstUVStride,
        void *consumerCudaStreamOpaque);

    bool warpFrameToHostNv12(
        float t,
        uint8_t *dstY, int dstYStride,
        uint8_t *dstUV, int dstUVStride);

    bool warpFrameToHostYuv420P(
        float t,
        uint8_t *dstY, int dstYStride,
        uint8_t *dstU, int dstUStride,
        uint8_t *dstV, int dstVStride);

private:
    struct Impl;
    Impl *m_impl = nullptr;
};

} // namespace purrmo
