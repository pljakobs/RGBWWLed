/**
 * RGBWWLed - simple Library for controlling RGB WarmWhite ColdWhite LEDs via PWM
 * @file
 * @author  Patrick Jahns http://github.com/patrickjahns
 *
 * All files of this project are provided under the LGPL v3 license.
 */
#include "RGBWWLed.h"
#include "RGBWWAnimatedChannel.h"
#include "RGBWWLedColor.h"
#include "RGBWWLedAnimation.h"
#include "RGBWWLedAnimationQ.h"
#include "RGBWWLedOutput.h"
#include <pgmspace.h>
/**************************************************************
 *                setup, init and settings
 **************************************************************/

RGBWWLed::RGBWWLed() {
    _current_color = HSVCT(0, 0, 0);
    _current_output = ChannelOutput(0, 0, 0, 0, 0);

    _pwm_output = nullptr;
}

RGBWWLed::~RGBWWLed() {
    Guard guard;
#ifdef ARCH_ESP32
    stopService();
#endif
    clearAnimationChannels();
    delete _pwm_output;
    _pwm_output = nullptr;
}

void RGBWWLed::clearAnimationChannels() {
    for (uint8_t i = 0; i < _ownedAnimationChannelCount; ++i) {
        delete _ownedAnimationChannels[i];
        _ownedAnimationChannels[i] = nullptr;
    }
    _ownedAnimationChannelCount = 0;
    _animChannelsHsv.clear();
    _animChannelsRaw.clear();
    _animationChannelsConfigured = false;
}

RGBWWAnimatedChannel* RGBWWLed::createAnimationChannel(ChannelGroup& group, CtrlChannel channel, int pwmChannel) {
    if (_ownedAnimationChannelCount >= _ownedAnimationChannels.size()) {
        return nullptr;
    }

    auto* animationChannel = new RGBWWAnimatedChannel(this);
    if(animationChannel == nullptr) {
        debug_e("RGBWWLed: unable to allocate animation channel");
        return nullptr;
    }
    _ownedAnimationChannels[_ownedAnimationChannelCount++] = animationChannel;
    if (pwmChannel >= 0) {
        animationChannel->setPwmChannelIndex(pwmChannel);
    }
    group[channel] = animationChannel;
    return animationChannel;
}

void RGBWWLed::bindAnimationChannel(ChannelGroup& group, CtrlChannel channel, RGBWWAnimatedChannel* animationChannel) {
    if (animationChannel != nullptr) {
        group[channel] = animationChannel;
    }
}

bool RGBWWLed::configureAnimationChannels(LightType lightType, RGBWW_CHANNELS singleChannel) {
    clearAnimationChannels();
    _lightType = lightType;
    _singleChannel = singleChannel;

    auto addHsv = [this](CtrlChannel channel) {
        return createAnimationChannel(_animChannelsHsv, channel);
    };
    auto addRaw = [this](CtrlChannel channel, RGBWW_CHANNELS pwmChannel) {
        return createAnimationChannel(_animChannelsRaw, channel, static_cast<int>(pwmChannel));
    };

    switch (lightType) {
    case LightType::RGBWWCW:
        addHsv(CtrlChannel::Hue);
        addHsv(CtrlChannel::Sat);
        addHsv(CtrlChannel::Val);
        addHsv(CtrlChannel::ColorTemp);
        addRaw(CtrlChannel::Red, RGBWW_CHANNELS::RED);
        addRaw(CtrlChannel::Green, RGBWW_CHANNELS::GREEN);
        addRaw(CtrlChannel::Blue, RGBWW_CHANNELS::BLUE);
        addRaw(CtrlChannel::WarmWhite, RGBWW_CHANNELS::WW);
        addRaw(CtrlChannel::ColdWhite, RGBWW_CHANNELS::CW);
        break;
    case LightType::RGBWW:
        addHsv(CtrlChannel::Hue);
        addHsv(CtrlChannel::Sat);
        addHsv(CtrlChannel::Val);
        addRaw(CtrlChannel::Red, RGBWW_CHANNELS::RED);
        addRaw(CtrlChannel::Green, RGBWW_CHANNELS::GREEN);
        addRaw(CtrlChannel::Blue, RGBWW_CHANNELS::BLUE);
        addRaw(CtrlChannel::WarmWhite, RGBWW_CHANNELS::WW);
        break;
    case LightType::RGBCW:
        addHsv(CtrlChannel::Hue);
        addHsv(CtrlChannel::Sat);
        addHsv(CtrlChannel::Val);
        addRaw(CtrlChannel::Red, RGBWW_CHANNELS::RED);
        addRaw(CtrlChannel::Green, RGBWW_CHANNELS::GREEN);
        addRaw(CtrlChannel::Blue, RGBWW_CHANNELS::BLUE);
        addRaw(CtrlChannel::ColdWhite, RGBWW_CHANNELS::CW);
        break;
    case LightType::RGB:
        addHsv(CtrlChannel::Hue);
        addHsv(CtrlChannel::Sat);
        addHsv(CtrlChannel::Val);
        addRaw(CtrlChannel::Red, RGBWW_CHANNELS::RED);
        addRaw(CtrlChannel::Green, RGBWW_CHANNELS::GREEN);
        addRaw(CtrlChannel::Blue, RGBWW_CHANNELS::BLUE);
        break;
    case LightType::WWCW:
        addHsv(CtrlChannel::Val);
        addHsv(CtrlChannel::ColorTemp);
        addRaw(CtrlChannel::WarmWhite, RGBWW_CHANNELS::WW);
        addRaw(CtrlChannel::ColdWhite, RGBWW_CHANNELS::CW);
        break;
    case LightType::WW:
    case LightType::CW:
    case LightType::SINGLE: {
        const auto rawChannel = lightType == LightType::WW ? RGBWW_CHANNELS::WW
                               : lightType == LightType::CW ? RGBWW_CHANNELS::CW
                                                            : singleChannel;
        const auto rawControlChannel = rawChannel == RGBWW_CHANNELS::RED ? CtrlChannel::Red
                                     : rawChannel == RGBWW_CHANNELS::GREEN ? CtrlChannel::Green
                                     : rawChannel == RGBWW_CHANNELS::BLUE ? CtrlChannel::Blue
                                     : rawChannel == RGBWW_CHANNELS::CW ? CtrlChannel::ColdWhite
                                                                        : CtrlChannel::WarmWhite;
        auto* valueChannel = createAnimationChannel(_animChannelsHsv, CtrlChannel::Val, static_cast<int>(rawChannel));
        bindAnimationChannel(_animChannelsRaw, rawControlChannel, valueChannel);
        break;
    }
    }

    switch (lightType) {
    case LightType::RGBWWCW:
    case LightType::WWCW:
        colorutils.setColorMode(RGBWWCW);
        break;
    case LightType::RGBWW:
    case LightType::WW:
        colorutils.setColorMode(RGBWW);
        break;
    case LightType::RGBCW:
    case LightType::CW:
        colorutils.setColorMode(RGBCW);
        break;
    case LightType::RGB:
        colorutils.setColorMode(RGB);
        break;
    case LightType::SINGLE:
        break;
    }

    const uint8_t expected = lightType == LightType::RGBWWCW ? 9
                           : lightType == LightType::RGBWW || lightType == LightType::RGBCW ? 7
                           : lightType == LightType::RGB ? 6
                           : lightType == LightType::WWCW ? 4 : 1;
    if(_ownedAnimationChannelCount != expected) {
        debug_e("RGBWWLed: incomplete animation channel allocation");
        clearAnimationChannels();
        return false;
    }
    _animationChannelsConfigured = true;
    return true;
}

void RGBWWLed::ensureDefaultAnimationChannels() {
    if (!_animationChannelsConfigured) {
        configureAnimationChannels(LightType::RGBWWCW, RGBWW_CHANNELS::WW);
    }
}

#ifdef ARCH_ESP32
Esp32HardwarePwm::Config config;

bool RGBWWLed::init(LightType lightType, const RGBWWPwmChannels& channels, RGBWW_CHANNELS singleChannel) {
    Guard guard;
    uint8_t expected = 0;
    switch(lightType) {
    case LightType::RGBWWCW: expected = 0x1f; break;
    case LightType::RGBWW: expected = 0x0f; break;
    case LightType::RGBCW: expected = 0x17; break;
    case LightType::RGB: expected = 0x07; break;
    case LightType::WWCW: expected = 0x18; break;
    case LightType::WW: expected = 0x08; break;
    case LightType::CW: expected = 0x10; break;
    case LightType::SINGLE:
        if(singleChannel < RGBWW_CHANNELS::RED || singleChannel >= RGBWW_CHANNELS::NUM_CHANNELS) {
            debug_e("RGBWWLed: invalid SINGLE channel");
            return false;
        }
        expected = 1U << singleChannel;
        break;
    default:
        debug_e("RGBWWLed: invalid light type");
        return false;
    }
    uint8_t actual = 0;
    for(size_t i = 0; i < channels.size(); ++i) {
        if(channels[i].bank != nullptr) actual |= 1U << i;
    }
    if(actual != expected) {
        debug_e("RGBWWLed: borrowed channels do not match light type");
        return false;
    }
    auto* output = new PWMOutput(channels);
    if(output == nullptr || !output->isInitialized()) {
        debug_e("RGBWWLed: borrowed PWM initialization failed");
        delete output;
        return false;
    }
    stopService();
    clearAnimationChannels();
    delete _pwm_output;
    _pwm_output = output;
    if(!configureAnimationChannels(lightType, singleChannel)) {
        delete _pwm_output;
        _pwm_output = nullptr;
        return false;
    }
    return true;
}

void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN,  const Esp32HardwarePwm::Config& config) {
    init(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, LightType::RGBWWCW, config);
}

void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                    const Esp32HardwarePwm::Config& config, RGBWW_CHANNELS singleChannel) {
    RGBWWPwmConfig outputConfig;
    outputConfig.primary = config;
    init(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, lightType, outputConfig, singleChannel);
}

void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, const RGBWWPwmConfig& config) {
    init(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, LightType::RGBWWCW, config);
}

void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                    const RGBWWPwmConfig& config, RGBWW_CHANNELS singleChannel) {
    Guard guard;
    stopService();
    configureAnimationChannels(lightType, singleChannel);
    delete _pwm_output;
    _pwm_output = new PWMOutput(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, config);
}
#else
void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, int pwmFrequency /* =200 */) {
    init(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, LightType::RGBWWCW, pwmFrequency);
}

void RGBWWLed::init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                    int pwmFrequency, RGBWW_CHANNELS singleChannel) {
    configureAnimationChannels(lightType, singleChannel);
    delete _pwm_output;
    _pwm_output = new PWMOutput(redPIN, greenPIN, bluePIN, wwPIN, cwPIN, pwmFrequency);
}
#endif

void RGBWWLed::getAnimChannelHsvColor(HSVCT& c) {
    if (_animChannelsHsv.contains(CtrlChannel::Hue)) c.hue = _animChannelsHsv[CtrlChannel::Hue]->getValue();
    if (_animChannelsHsv.contains(CtrlChannel::Sat)) c.sat = _animChannelsHsv[CtrlChannel::Sat]->getValue();
    if (_animChannelsHsv.contains(CtrlChannel::Val)) c.val = _animChannelsHsv[CtrlChannel::Val]->getValue();
    if (_animChannelsHsv.contains(CtrlChannel::ColorTemp)) c.ct = _animChannelsHsv[CtrlChannel::ColorTemp]->getValue();
}

void RGBWWLed::getAnimChannelRawOutput(ChannelOutput& o) {
    o = ChannelOutput(0, 0, 0, 0, 0);
    if (_animChannelsRaw.contains(CtrlChannel::Red)) o.r = _animChannelsRaw[CtrlChannel::Red]->getValue();
    if (_animChannelsRaw.contains(CtrlChannel::Green)) o.g = _animChannelsRaw[CtrlChannel::Green]->getValue();
    if (_animChannelsRaw.contains(CtrlChannel::Blue)) o.b = _animChannelsRaw[CtrlChannel::Blue]->getValue();
    if (_animChannelsRaw.contains(CtrlChannel::WarmWhite)) o.ww = _animChannelsRaw[CtrlChannel::WarmWhite]->getValue();
    if (_animChannelsRaw.contains(CtrlChannel::ColdWhite)) o.cw = _animChannelsRaw[CtrlChannel::ColdWhite]->getValue();
}

/**************************************************************
 *                     OUTPUT
 **************************************************************/

bool RGBWWLed::processChannelGroup(const ChannelGroup& cg, uint32_t steps) {
    bool animFinished = false;
    for (unsigned i = 0; i < cg.count(); ++i) {
        CtrlChannel ch = cg.keyAt(i);
        RGBWWAnimatedChannel* pCh = cg.valueAt(i);
#ifdef ARCH_ESP32
        animFinished |= pCh->process(steps, _serviceIntervalUs, _frameEndUs);
#else
        animFinished |= pCh->process(steps);
#endif
#ifdef ARCH_ESP32
        if(pCh->isTransitionFrame()) {
            if(_mode == ColorMode::Hsv) {
                _frameFadeMask = 0x1f;
            } else {
                const int index = ch == CtrlChannel::Red ? RGBWW_CHANNELS::RED
                                : ch == CtrlChannel::Green ? RGBWW_CHANNELS::GREEN
                                : ch == CtrlChannel::Blue ? RGBWW_CHANNELS::BLUE
                                : ch == CtrlChannel::WarmWhite ? RGBWW_CHANNELS::WW
                                : RGBWW_CHANNELS::CW;
                _frameFadeMask |= 1U << index;
            }
        }
#endif
    }
    return animFinished;
}

bool RGBWWLed::show() {
    Guard guard;
#ifdef ARCH_ESP32
    if(_serviceId != 0) {
        const bool finished = _serviceFinished;
        _serviceFinished = false;
        return finished;
    }
#endif
    return render();
}

bool RGBWWLed::render(uint32_t steps) {
    _rendering = true;
#ifdef ARCH_ESP32
    _frameFadeMask = 0;
#endif
    ensureDefaultAnimationChannels();
    bool animFinished = false;
    switch (_mode) {
    case ColorMode::Hsv: {
        animFinished |= processChannelGroup(_animChannelsHsv, steps);

        HSVCT c;
        getAnimChannelHsvColor(c);

        //debug_i("NEW: h:%d, s:%d, v:%d, ct: %d", c.h, c.s, c.v, c.ct);

        this->setOutput(c);

        break;
    }
    case ColorMode::Raw: {
        animFinished |= processChannelGroup(_animChannelsRaw, steps);

        ChannelOutput o;
        getAnimChannelRawOutput(o);
        this->setOutput(o);
        break;
    }
    }

    _rendering = false;
    return animFinished;
}

void RGBWWLed::refresh() {
    Guard guard;
    setOutput(_current_color);
}

ChannelOutput RGBWWLed::getCurrentOutput() const {
    Guard guard;
    return _current_output;
}

HSVCT RGBWWLed::getCurrentColor() const {
    Guard guard;
    return _current_color;
}

void RGBWWLed::setOutput(HSVCT& outputcolor) {
    Guard guard;
    if(!_rendering) {
        RequestHSVCT channels;
        channels.h = AbsOrRelValue(outputcolor.h);
        channels.s = AbsOrRelValue(outputcolor.s);
        channels.v = AbsOrRelValue(outputcolor.v);
        channels.ct = AbsOrRelValue(outputcolor.ct);
        colorDirectHSV(channels);
    }
    //debug_i("RGBWWLed::setOuput (HSV) ct:%i\n",outputcolor.ct);
    _current_color = outputcolor;

    if (_lightType == LightType::SINGLE) {
        ChannelOutput output(0, 0, 0, 0, 0);
        switch (_singleChannel) {
        case RGBWW_CHANNELS::RED: output.r = outputcolor.v; break;
        case RGBWW_CHANNELS::GREEN: output.g = outputcolor.v; break;
        case RGBWW_CHANNELS::BLUE: output.b = outputcolor.v; break;
        case RGBWW_CHANNELS::CW: output.cw = outputcolor.v; break;
        case RGBWW_CHANNELS::WW:
        default: output.ww = outputcolor.v; break;
        }
        renderOutput(output, false);
        return;
    }

    RGBWCT rgbwk;
    colorutils.HSVtoRGB(outputcolor, rgbwk);
    setOutput(rgbwk);
}

void RGBWWLed::setOutput(RGBWCT& outputcolor) {
    Guard guard;
    //debug_i("RGBWWLed::setOuput (RGB) ct:%i\n",outputcolor.ct);
    ChannelOutput output;
    colorutils.whiteBalance(outputcolor, output);
    renderOutput(output, false);
}

void RGBWWLed::setOutput(ChannelOutput& output) {
    Guard guard;
    if(!_rendering) colorDirectRAW(RequestChannelOutput(output));
    renderOutput(output, true);
}

void RGBWWLed::renderOutput(ChannelOutput& output, bool linear) {
    if (_pwm_output != NULL) {
        if(!linear) colorutils.correctBrightness(output);
        _current_output = output;
        const auto duty = [this, linear](int value) {
            return linear ? linearPwmDuty(value) : getDimCurveValue(value);
        };
        const std::array<int, RGBWW_CHANNELS::NUM_CHANNELS> duties = {
            duty(output.r), duty(output.g), duty(output.b), duty(output.ww), duty(output.cw)};
#ifdef ARCH_ESP32
        if(_frameEndUs != 0) {
            _pwm_output->setFrame(duties, _frameFadeMask, _frameEndUs);
        } else
#endif
        _pwm_output->setOutput(duties[0], duties[1], duties[2], duties[3], duties[4]);
    }
}

int RGBWWLed::linearPwmDuty(int value) {
    const int rawMax = RGBWWRawRange::maxValue();
    value = std::max(0, std::min(value, rawMax));
    return (uint64_t(value) * calculate_pwm_max_value() + rawMax / 2) / rawMax;
}

int RGBWWLed::getPwmDutyForChannel(int pwmChannel, int value) const {
    Guard guard;
    if(pwmChannel < 0 || pwmChannel >= RGBWW_CHANNELS::NUM_CHANNELS) return 0;
    return linearPwmDuty(value);
}

void RGBWWLed::setOutputRaw(int& red, int& green, int& blue, int& wwhite, int& cwhite) {
    Guard guard;
    if (_pwm_output != NULL) {
        _current_output = ChannelOutput(red, green, blue, wwhite, cwhite);
        _pwm_output->setOutput(red, green, blue, wwhite, cwhite);
    }
}

/**************************************************************
 *                 ANIMATION/TRANSITION
 **************************************************************/

void RGBWWLed::setMode(ColorMode mode) {
    if(_mode == mode) return;
    if(mode == ColorMode::Raw) {
        // _current_output still holds HSV-pipeline logical values
        // (0..RGBWW_CALC_MAXVAL); rescale them into the RAW domain.
        const int rawMax = RGBWWRawRange::maxValue();
        if(rawMax != RGBWW_CALC_MAXVAL) {
            auto toRaw = [rawMax](int value) {
                value = std::max(0, std::min(value, RGBWW_CALC_MAXVAL));
                return int((int64_t(value) * rawMax + RGBWW_CALC_MAXVAL / 2) / RGBWW_CALC_MAXVAL);
            };
            _current_output.r = toRaw(_current_output.r);
            _current_output.g = toRaw(_current_output.g);
            _current_output.b = toRaw(_current_output.b);
            _current_output.ww = toRaw(_current_output.ww);
            _current_output.cw = toRaw(_current_output.cw);
        }
        colorDirectRAW(RequestChannelOutput(_current_output));
    } else {
        colorDirectHSV(RequestHSVCT(_current_color));
    }
    _mode = mode;
}

void RGBWWLed::blink(const ChannelList& channels, int time, QueuePolicy queuePolicy, bool requeue, const String& name) {
    Guard guard;
    ensureDefaultAnimationChannels();
    auto addBlink = [this, time, queuePolicy, requeue, &name](ChannelGroup& group, CtrlChannel channel) {
        if (group.contains(channel)) {
            group[channel]->pushAnimation(new AnimBlink(time, this, channel, requeue, name), queuePolicy);
        }
    };

    if (_mode == ColorMode::Hsv) {
        if (channels.size() == 0 || channels.contains(CtrlChannel::Val)) addBlink(_animChannelsHsv, CtrlChannel::Val);
        if (channels.contains(CtrlChannel::Sat)) addBlink(_animChannelsHsv, CtrlChannel::Sat);
        if (channels.contains(CtrlChannel::Hue)) addBlink(_animChannelsHsv, CtrlChannel::Hue);
    } else {
        if (channels.size() == 0 || channels.contains(CtrlChannel::WarmWhite)) addBlink(_animChannelsRaw, CtrlChannel::WarmWhite);
        if (channels.size() == 0 || channels.contains(CtrlChannel::ColdWhite)) addBlink(_animChannelsRaw, CtrlChannel::ColdWhite);
        if (channels.contains(CtrlChannel::Red)) addBlink(_animChannelsRaw, CtrlChannel::Red);
        if (channels.contains(CtrlChannel::Green)) addBlink(_animChannelsRaw, CtrlChannel::Green);
        if (channels.contains(CtrlChannel::Blue)) addBlink(_animChannelsRaw, CtrlChannel::Blue);
    }
}

//// setHSV ////////////////////////////////////////////////////////////////////////////////////////////////////

bool RGBWWLed::setHSV(const RequestHSVCT& color, QueuePolicy queuePolicy, bool requeue, const String& name) {
    debug_i("RGBWWLed::setHSV ct: %f\n",color.ct.hasValue() ? (float)color.ct.getValue() : -1.0f ); 
    return setHSV(color, 0, queuePolicy, requeue, name);
}

bool RGBWWLed::setHSV(const RequestHSVCT& color, int time, QueuePolicy queuePolicy, bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Hsv);
    debug_i("RGBWWLed::setHSV ct: %f\n",color.ct.hasValue() ? (float)color.ct.getValue() : -1.0f ); 

    bool result = true;
    result &= pushAnimSetAndStay(color.h,  time, queuePolicy, CtrlChannel::Hue, requeue, name);
    result &= pushAnimSetAndStay(color.s,  time, queuePolicy, CtrlChannel::Sat, requeue, name);
    result &= pushAnimSetAndStay(color.v,  time, queuePolicy, CtrlChannel::Val, requeue, name);
    result &= pushAnimSetAndStay(color.ct, time, queuePolicy, CtrlChannel::ColorTemp, requeue, name);
    return result;
}

//// fadeHSV ////////////////////////////////////////////////////////////////////////////////////////////////////

bool RGBWWLed::fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& ramp, int direction, bool requeue, const String& name) {
    return fadeHSV(color, ramp, direction, QueuePolicy::Single, requeue, name);
}

bool RGBWWLed::fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& ramp, QueuePolicy queuePolicy, bool requeue, const String& name) {
    return fadeHSV(color, ramp, 1, queuePolicy, requeue, name);
}

bool RGBWWLed::fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& ramp, int direction, QueuePolicy queuePolicy, bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Hsv);

    bool result = true;
    if (ramp.type == RampTimeOrSpeed::Type::Time && (ramp.value == 0.0 || ramp.value < RGBWW_MINTIMEDIFF)) {
        result &= pushAnimSetAndStay(color.h,  0, queuePolicy, CtrlChannel::Hue,       requeue, name);
        result &= pushAnimSetAndStay(color.s,  0, queuePolicy, CtrlChannel::Sat,       requeue, name);
        result &= pushAnimSetAndStay(color.v,  0, queuePolicy, CtrlChannel::Val,       requeue, name);
        result &= pushAnimSetAndStay(color.ct, 0, queuePolicy, CtrlChannel::ColorTemp, requeue, name);
    } else {
        result &= pushAnimTransitionCircularHue(color.h, ramp, direction, queuePolicy, CtrlChannel::Hue, requeue, name);
        result &= pushAnimTransition(color.s,  ramp, queuePolicy, CtrlChannel::Sat,       requeue, name);
        result &= pushAnimTransition(color.v,  ramp, queuePolicy, CtrlChannel::Val,       requeue, name);
        result &= pushAnimTransition(color.ct, ramp, queuePolicy, CtrlChannel::ColorTemp, requeue, name);
    }
    return result;
}

bool RGBWWLed::fadeHSV(const RequestHSVCT& colorFrom, const RequestHSVCT& color, const RampTimeOrSpeed& ramp, int direction, QueuePolicy queuePolicy,
        bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Hsv);

    bool result = true;
    if (ramp.type == RampTimeOrSpeed::Type::Time && (ramp.value == 0.0 || ramp.value < RGBWW_MINTIMEDIFF)) {
        result &= pushAnimSetAndStay(color.h,  0, queuePolicy, CtrlChannel::Hue,       requeue, name);
        result &= pushAnimSetAndStay(color.s,  0, queuePolicy, CtrlChannel::Sat,       requeue, name);
        result &= pushAnimSetAndStay(color.v,  0, queuePolicy, CtrlChannel::Val,       requeue, name);
        result &= pushAnimSetAndStay(color.ct, 0, queuePolicy, CtrlChannel::ColorTemp, requeue, name);
    } else {
        result &= pushAnimTransitionCircularHue(colorFrom.h, color.h, ramp, direction, queuePolicy, CtrlChannel::Hue, requeue, name);
        result &= pushAnimTransition(colorFrom.s,  color.s,  ramp, queuePolicy, CtrlChannel::Sat,       requeue, name);
        result &= pushAnimTransition(colorFrom.v,  color.v,  ramp, queuePolicy, CtrlChannel::Val,       requeue, name);
        result &= pushAnimTransition(colorFrom.ct, color.ct, ramp, queuePolicy, CtrlChannel::ColorTemp, requeue, name);
    }
    return result;
}

//// setRAW ////////////////////////////////////////////////////////////////////////////////////////////////////

bool RGBWWLed::setRAW(const RequestChannelOutput& output, QueuePolicy queuePolicy, bool requeue, const String& name) {
    return setRAW(output, 0, queuePolicy, requeue, name);
}

bool RGBWWLed::setRAW(const RequestChannelOutput& output, int time, QueuePolicy queuePolicy, bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Raw);

    bool result = true;
    result &= pushAnimSetAndStay(output.r,  time, queuePolicy, CtrlChannel::Red,       requeue, name);
    result &= pushAnimSetAndStay(output.g,  time, queuePolicy, CtrlChannel::Green,     requeue, name);
    result &= pushAnimSetAndStay(output.b,  time, queuePolicy, CtrlChannel::Blue,      requeue, name);
    result &= pushAnimSetAndStay(output.cw, time, queuePolicy, CtrlChannel::ColdWhite, requeue, name);
    result &= pushAnimSetAndStay(output.ww, time, queuePolicy, CtrlChannel::WarmWhite, requeue, name);
    return result;
}

//// fadeRAW ////////////////////////////////////////////////////////////////////////////////////////////////////

bool RGBWWLed::fadeRAW(const RequestChannelOutput& output, const RampTimeOrSpeed& ramp, QueuePolicy queuePolicy, bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Raw);

    bool result = true;
    if (ramp.type == RampTimeOrSpeed::Type::Time && (ramp.value == 0.0 || ramp.value < RGBWW_MINTIMEDIFF)) {
        result &= pushAnimSetAndStay(output.r,  0, queuePolicy, CtrlChannel::Red,       requeue, name);
        result &= pushAnimSetAndStay(output.g,  0, queuePolicy, CtrlChannel::Green,     requeue, name);
        result &= pushAnimSetAndStay(output.b,  0, queuePolicy, CtrlChannel::Blue,      requeue, name);
        result &= pushAnimSetAndStay(output.ww, 0, queuePolicy, CtrlChannel::WarmWhite, requeue, name);
        result &= pushAnimSetAndStay(output.cw, 0, queuePolicy, CtrlChannel::ColdWhite, requeue, name);
    } else {
        result &= pushAnimTransition(output.r,  ramp, queuePolicy, CtrlChannel::Red,       requeue, name);
        result &= pushAnimTransition(output.g,  ramp, queuePolicy, CtrlChannel::Green,     requeue, name);
        result &= pushAnimTransition(output.b,  ramp, queuePolicy, CtrlChannel::Blue,      requeue, name);
        result &= pushAnimTransition(output.ww, ramp, queuePolicy, CtrlChannel::WarmWhite, requeue, name);
        result &= pushAnimTransition(output.cw, ramp, queuePolicy, CtrlChannel::ColdWhite, requeue, name);
    }
    return result;
}

bool RGBWWLed::fadeRAW(const RequestChannelOutput& output_from, const RequestChannelOutput& output, const RampTimeOrSpeed& ramp, QueuePolicy queuePolicy,
        bool requeue, const String& name) {
    Guard guard;
    setMode(ColorMode::Raw);

    bool result = true;
    if (ramp.type == RampTimeOrSpeed::Type::Time && (ramp.value == 0.0 || ramp.value < RGBWW_MINTIMEDIFF)) {
        result &= pushAnimSetAndStay(output.r,  0, queuePolicy, CtrlChannel::Red,       requeue, name);
        result &= pushAnimSetAndStay(output.g,  0, queuePolicy, CtrlChannel::Green,     requeue, name);
        result &= pushAnimSetAndStay(output.b,  0, queuePolicy, CtrlChannel::Blue,      requeue, name);
        result &= pushAnimSetAndStay(output.ww, 0, queuePolicy, CtrlChannel::WarmWhite, requeue, name);
        result &= pushAnimSetAndStay(output.cw, 0, queuePolicy, CtrlChannel::ColdWhite, requeue, name);
    } else {
        result &= pushAnimTransition(output_from.r,  output.r,  ramp, queuePolicy, CtrlChannel::Red,       requeue, name);
        result &= pushAnimTransition(output_from.g,  output.g,  ramp, queuePolicy, CtrlChannel::Green,     requeue, name);
        result &= pushAnimTransition(output_from.b,  output.b,  ramp, queuePolicy, CtrlChannel::Blue,      requeue, name);
        result &= pushAnimTransition(output_from.ww, output.ww, ramp, queuePolicy, CtrlChannel::WarmWhite, requeue, name);
        result &= pushAnimTransition(output_from.cw, output.cw, ramp, queuePolicy, CtrlChannel::ColdWhite, requeue, name);
    }
    return result;
}

void RGBWWLed::colorDirectHSV(const RequestHSVCT& output) {
    Guard guard;
    ensureDefaultAnimationChannels();
    if (output.h.hasValue()) {
        if (_animChannelsHsv.contains(CtrlChannel::Hue)) _animChannelsHsv[CtrlChannel::Hue]->setValue(output.h.getValue());
    }
    if (output.s.hasValue()) {
        if (_animChannelsHsv.contains(CtrlChannel::Sat)) _animChannelsHsv[CtrlChannel::Sat]->setValue(output.s.getValue());
    }
    if (output.v.hasValue()) {
        if (_animChannelsHsv.contains(CtrlChannel::Val)) _animChannelsHsv[CtrlChannel::Val]->setValue(output.v.getValue());
    }
    if (output.ct.hasValue()) {
        if (_animChannelsHsv.contains(CtrlChannel::ColorTemp)) _animChannelsHsv[CtrlChannel::ColorTemp]->setValue(output.ct.getValue());
    }
}

void RGBWWLed::colorDirectRAW(const RequestChannelOutput& output) {
    Guard guard;
    ensureDefaultAnimationChannels();
    if (output.r.hasValue()) {
        if (_animChannelsRaw.contains(CtrlChannel::Red)) _animChannelsRaw[CtrlChannel::Red]->setValue(output.r.getValue());
    }
    if (output.g.hasValue()) {
        if (_animChannelsRaw.contains(CtrlChannel::Green)) _animChannelsRaw[CtrlChannel::Green]->setValue(output.g.getValue());
    }
    if (output.b.hasValue()) {
        if (_animChannelsRaw.contains(CtrlChannel::Blue)) _animChannelsRaw[CtrlChannel::Blue]->setValue(output.b.getValue());
    }
    if (output.ww.hasValue()) {
        if (_animChannelsRaw.contains(CtrlChannel::WarmWhite)) _animChannelsRaw[CtrlChannel::WarmWhite]->setValue(output.ww.getValue());
    }
    if (output.cw.hasValue()) {
        if (_animChannelsRaw.contains(CtrlChannel::ColdWhite)) _animChannelsRaw[CtrlChannel::ColdWhite]->setValue(output.cw.getValue());
    }
}

bool RGBWWLed::pushAnimSetAndStay(const Optional<AbsOrRelValue>& val, int time, QueuePolicy queuePolicy, CtrlChannel ch, bool requeue, const String& name) {
    if (!val.hasValue())
        return true;
    RGBWWLedAnimation* pAnim = new AnimSetAndStay(val, time, this, ch, requeue, name);
    return dispatchAnimation(pAnim, ch, queuePolicy);
}

bool RGBWWLed::pushAnimTransition(const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& change, QueuePolicy queuePolicy, CtrlChannel ch, bool requeue,
        const String& name) {
    if (!val.hasValue())
        return true;
    RGBWWLedAnimation* pAnim = new AnimTransition(val, change, this, ch, requeue, name);
    return dispatchAnimation(pAnim, ch, queuePolicy);
}

bool RGBWWLed::pushAnimTransition(const AbsOrRelValue& from, const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& change, QueuePolicy queuePolicy,
        CtrlChannel ch, bool requeue, const String& name) {
    if (!val.hasValue())
        return true;
    RGBWWLedAnimation* pAnim = new AnimTransition(from, val, change, this, ch, requeue, name);
    return dispatchAnimation(pAnim, ch, queuePolicy);
}

bool RGBWWLed::pushAnimTransitionCircularHue(const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& change, int direction, QueuePolicy queuePolicy,
        CtrlChannel ch, bool requeue, const String& name) {
    if (!val.hasValue()) {
        return true;
    }
    RGBWWLedAnimation* pAnim = new AnimTransitionCircularHue(val, change, direction, this, ch, requeue, name);
    return dispatchAnimation(pAnim, ch, queuePolicy);
}

bool RGBWWLed::pushAnimTransitionCircularHue(const AbsOrRelValue& from, const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& change, int direction,
        QueuePolicy queuePolicy, CtrlChannel ch, bool requeue, const String& name) {
    if (!val.hasValue())
        return true;
    RGBWWLedAnimation* pAnim = new AnimTransitionCircularHue(from, val, change, direction, this, ch, requeue, name);
    return dispatchAnimation(pAnim, ch, queuePolicy);
}

bool RGBWWLed::dispatchAnimation(RGBWWLedAnimation* pAnim, CtrlChannel ch, QueuePolicy queuePolicy, const ChannelList& channels) {
    ensureDefaultAnimationChannels();
    ChannelGroup* group = nullptr;
    switch (ch) {
    case CtrlChannel::Hue:
    case CtrlChannel::Sat:
    case CtrlChannel::Val:
    case CtrlChannel::ColorTemp:
        group = &_animChannelsHsv;
        break;
    case CtrlChannel::Red:
    case CtrlChannel::Green:
    case CtrlChannel::Blue:
    case CtrlChannel::WarmWhite:
    case CtrlChannel::ColdWhite:
        group = &_animChannelsRaw;
        break;
    default:
        delete pAnim;
        return false;
    }

    if (!group->contains(ch)) {
        delete pAnim;
        return true;
    }
    return (*group)[ch]->pushAnimation(pAnim, queuePolicy);
}

void RGBWWLed::clearAnimationQueue(const ChannelList& channels) {
    Guard guard;
    callForChannels(_animChannelsHsv, &RGBWWAnimatedChannel::clearAnimationQueue, channels);
    callForChannels(_animChannelsRaw, &RGBWWAnimatedChannel::clearAnimationQueue, channels);
}

void RGBWWLed::skipAnimation(const ChannelList& channels) {
    Guard guard;
    callForChannels(_animChannelsHsv, &RGBWWAnimatedChannel::skipAnimation, channels);
    callForChannels(_animChannelsRaw, &RGBWWAnimatedChannel::skipAnimation, channels);
}

void RGBWWLed::pauseAnimation(const ChannelList& channels) {
    Guard guard;
    callForChannels(_animChannelsHsv, &RGBWWAnimatedChannel::pauseAnimation, channels);
    callForChannels(_animChannelsRaw, &RGBWWAnimatedChannel::pauseAnimation, channels);
}

void RGBWWLed::continueAnimation(const ChannelList& channels) {
    Guard guard;
    callForChannels(_animChannelsHsv, &RGBWWAnimatedChannel::continueAnimation, channels);
    callForChannels(_animChannelsRaw, &RGBWWAnimatedChannel::continueAnimation, channels);
}

void RGBWWLed::callForChannels(const ChannelGroup& group, void (RGBWWAnimatedChannel::*fnc)(), const ChannelList& channels) {
    const bool all = (channels.size() == 0);

    for (unsigned i = 0; i < group.count(); ++i) {
        if (!all && !channels.contains(group.keyAt(i)))
            continue;
        (group.valueAt(i)->*fnc)();
    }
}

void RGBWWLed::onAnimationFinished(const String& name, bool requeued) {
}

void RGBWWLed::animationFinished(const String& name, bool requeued) {
    Guard guard;
#ifdef ARCH_ESP32
    if(_serviceId != 0) {
        if(_frameEndUs != 0) {
            _frameNotifications[name] = requeued;
        } else {
            _notifications[name] = requeued;
        }
        return;
    }
#endif
    onAnimationFinished(name, requeued);
}
