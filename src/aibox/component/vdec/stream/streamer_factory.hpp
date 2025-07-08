#ifndef _AX650N_AIBOX_COMPONENT_VDEC_STREAM_STREAMERFACTORY_H_
#define _AX650N_AIBOX_COMPONENT_VDEC_STREAM_STREAMERFACTORY_H_

#include "ax_singleton.h"
#include "file_streamer.hpp"
#ifndef __RTSP_UNSUPPORT__
#include "rtsp_streamer.hpp"
#endif
#include "make_unique.hpp"

#include <algorithm>

/**
 * @brief
 *
 */
class StreamerFactory : public AXSingleton<StreamerFactory> {
    friend class AXSingleton<StreamerFactory>;

public:
    IStreamerHandlerPtr CreateHandler(const std::string& strPath) noexcept {
        std::string s = strPath;
        std::transform(s.begin(), s.end(), s.begin(), (int (*)(int))tolower);
        STREAM_TYPE_E eType = (s.find("rtsp:") != std::string::npos) ? STREAM_TYPE_E::RTSP : STREAM_TYPE_E::FILE;
        switch (eType) {
            case STREAM_TYPE_E::FILE:
                return std::make_unique<FileStreamer>();
#ifndef __RTSP_UNSUPPORT__
            case STREAM_TYPE_E::RTSP:
                return std::make_unique<RtspStreamer>();
#endif
            default:
                break;
        }

        return nullptr;
    }

private:
    StreamerFactory(AX_VOID) noexcept = default;
    virtual ~StreamerFactory(AX_VOID) = default;
};

#endif // _AX650N_AIBOX_COMPONENT_VDEC_STREAM_STREAMERFACTORY_H_
