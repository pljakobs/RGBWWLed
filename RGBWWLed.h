/**
 * @file
 * @author  Patrick Jahns http://github.com/patrickjahns
 * @version 0.7.3
 *
 * @section LICENSE
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 3 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details at
 * https://www.gnu.org/copyleft/gpl.html
 *
 * @section DESCRIPTION
 * This Library provides Methods for controlling LED RGB, WarmWhite and
 * ColdWhite Led(stripes) via PWM. The Library can either use the standard
 * ARDUINO PWM Implementation or if available the espressif ESP8266 SDK
 * Pwm.
 *
 * The Library can handle different color modes (RGB, RGB+WarmWhite,
 * RGB+ColdWhite, RGB+WarmWhite+ColdWhite) and offeres different calculation
 * models for outputting HSV colors
 *
 * The Library offers various adjustments (i.e. maximum brightness of each
 * channel, adjusting HSV basecolors etc..)
 *
 * It also provides a simple interface for creating Animations and
 * queuing several animations/colors to a complex animation
 */

#pragma once

#include <Arduino.h>
#include <Wiring/WHashMap.h>
#include <array>
#ifdef ARCH_ESP32
	#include <Esp32HardwarePwm.h>
#endif
#include "RGBWWTypes.h"
#include "RGBWWconst.h"
#include "RGBWWLedColor.h"
#include "RGBWWLedAnimation.h"
#include "RGBWWLedOutput.h"
class RGBWWLedAnimation;
class RGBWWLedAnimationQ;
class RGBWWColorUtils;
class PWMOutput;
class RGBWWAnimatedChannel;
class RGBWWLedService;
/**
 *
 */
class RGBWWLed {
public:
    enum class ColorMode {
        Hsv, Raw,
    };

    RGBWWLed();
    virtual ~RGBWWLed();
    RGBWWLed(const RGBWWLed&) = delete;
    RGBWWLed& operator=(const RGBWWLed&) = delete;

    // Also use this guard around external colorutils/PWM access during servicing.
    class Guard {
    public:
        Guard();
        ~Guard();
        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;
    };

#ifdef ARCH_ESP32
    using ServiceCallback = void (*)(void*);
    bool startService(ServiceCallback callback = nullptr, void* argument = nullptr);
    void stopService();
    bool isServiceRunning() const;
    bool setServiceIntervalUs(uint32_t interval);
    uint32_t takeServiceSteps();
#endif

    typedef Vector<CtrlChannel> ChannelList;

        void getChannels(ChannelList& channels, ColorMode mode = ColorMode::Raw) const {
                Guard guard;
                const auto& group = mode == ColorMode::Raw ? _animChannelsRaw : _animChannelsHsv;
                channels.clear();
                for (unsigned index = 0; index < group.count(); ++index) {
                        channels.addElement(group.keyAt(index));
                }
        }

        bool usesNamedRawChannels() const {
                Guard guard;
                switch (_lightType) {
                case LightType::RGBWWCW:
                case LightType::RGBWW:
                case LightType::RGBCW:
                case LightType::RGB:
                        return true;
                default:
                        return false;
                }
        }

    /**
     * Initialize the the LED Controller
     *
     * @param redPIN	int representing the MC pin for the red channel
     * @param greenPIN  int representing the MC pin for the green channel
     * @param bluePIN   int representing the MC pin for the blue channel
     * @param wwPIN     int representing the MC pin for the warm white channel
     * @param cwPIN		int representing the MC pin for the cold white channel
     * @param pwmFrequency (default 200)
     */
    void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, int pwmFrequency = 200);
        void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                          int pwmFrequency = 200, RGBWW_CHANNELS singleChannel = RGBWW_CHANNELS::WW);
    #ifdef ARCH_ESP32
        LightType getLightType() const { Guard guard; return _lightType; }
        bool init(LightType lightType, const RGBWWPwmChannels& channels,
                  RGBWW_CHANNELS singleChannel = RGBWW_CHANNELS::WW);
    void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN,  const Esp32HardwarePwm::Config& config);
        void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                          const Esp32HardwarePwm::Config& config, RGBWW_CHANNELS singleChannel = RGBWW_CHANNELS::WW);
        void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, const RGBWWPwmConfig& config);
        void init(int redPIN, int greenPIN, int bluePIN, int wwPIN, int cwPIN, LightType lightType,
                          const RGBWWPwmConfig& config, RGBWW_CHANNELS singleChannel = RGBWW_CHANNELS::WW);
    #endif
    /**
     * Advance animations/output in manual mode. With automatic servicing,
     * only consume the completion flag; the worker owns advancement.
     * @retval true at least one animation finished
     * @retval false no animation finished
     */
    bool show();

    /**
     * Refreshs the current output.
     * Usefull when changing brightness, white or color correction
     *
     */
    void refresh();

    /**
     * Set Output to given HSVK color.
     * Converts HSVK into seperate color channels (r,g,b,w)
     * and applies brightness and white correction
     *
     * @param HSVK&	outputcolor
     */
    void setOutput(HSVCT& color);

    /**
     * Sets the output of the Controller to the given RGBWK
     * while applying brightness and white correction
     *
     * @param RGBWK& outputcolor
     */
    void setOutput(RGBWCT& color);

    /**
     * Sets the output of the controller to the specified
     * channel values (with internal brightness correction)
     */
    void setOutput(ChannelOutput& output);

    /**
     * Directly set the PWM values without color correction or white balance.
     * Assumes the values are in the range of [0, PWMMAXVAL].
     *
     * @param int&	red
     * @param int&	green
     * @param int&	blue
     * @param int&	wwhite
     * @param int&	cwhite
     */
    void setOutputRaw(int& red, int& green, int& blue, int& cwhite, int& wwhite);

    /**
     * Returns an HSVK object representing the current color
     *
     * @return HSVK current color
     */
    HSVCT getCurrentColor() const;

    /**
     * Returns the current values for each channel
     *
     * #return ChannelOutput current value of all channels
     */
    ChannelOutput getCurrentOutput() const;

    /**
     * 	Output specified color
     *  (until a new color is set)
     *
     * @param color
     * @param queue
     */
    bool setHSV(const RequestHSVCT& color, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false, const String& name = "");

    /**
     * Output color for time x
     * if time x has passed it will continue with the next
     * color/transition in the animat queue
     *
     * @param color
     * @param time
     * @param queue
     */
    bool setHSV(const RequestHSVCT& color, int time, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false, const String& name = "");

    /**
     * Fade to specified HSVK color
     *
     * @param color 	new color
     * @param time		duration of transition in ms
     * @param direction direction of transition (0= long/ 1=short)
     */
    bool fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& change, int direction, bool requeue = false, const String& name = "");

    /**
     * Fade to specified HSVK color
     *
     * @param color 	new color
     * @param time		duration of transition in ms
     * @param queue		directly execute fade or queue it
     */
    bool fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& change, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false,
            const String& name = "");

    /**
     * Fade to specified HSVK color
     *
     * @param color 	new color
     * @param time		duration of transition in ms
     * @param direction direction of transition (0= long/ 1=short)
     * @param queue		directly execute fade or queue it
     */
    bool fadeHSV(const RequestHSVCT& color, const RampTimeOrSpeed& change, int direction = 1, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue =
            false, const String& name = "");

    /**
     * Fade from one color (colorFrom) to another color
     *
     * @param colorFrom starting color of transition
     * @param color 	ending color of transition
     * @param time		duration of transition in ms
     * @param direction direction of transition (0= long/ 1=short)
     * @param queue		directly execute fade or queue it
     */
    bool fadeHSV(const RequestHSVCT& colorFrom, const RequestHSVCT& color, const RampTimeOrSpeed& change, int direction = 1, QueuePolicy queuePolicy =
            QueuePolicy::Single, bool requeue = false, const String& name = "");

    //TODO: add documentation
    /**
     *
     * @param output
     */
    bool setRAW(const RequestChannelOutput& output, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false, const String& name = "");

    //TODO: add documentation
    /**
     *
     * @param output
     * @param time
     * @param queue
     */
    bool setRAW(const RequestChannelOutput& output, int time, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false, const String& name = "");

    //TODO: add documentation
    /**
     *
     * @param output
     * @param time
     * @param queue
     */
    bool fadeRAW(const RequestChannelOutput& output, const RampTimeOrSpeed& change, QueuePolicy queuePolicy = QueuePolicy::Single, bool requeue = false,
            const String& name = "");

    //TODO: add documentation
    /**
     *
     * @param output_from
     * @param output
     * @param time
     * @param queue
     */
    bool fadeRAW(const RequestChannelOutput& output_from, const RequestChannelOutput& output, const RampTimeOrSpeed& change, QueuePolicy queuePolicy =
            QueuePolicy::Single, bool requeue = false, const String& name = "");

    void colorDirectHSV(const RequestHSVCT& output);
    void colorDirectRAW(const RequestChannelOutput& output);

    void blink(const ChannelList& channels = ChannelList(), int time = 100, QueuePolicy queuePolicy = QueuePolicy::Front, bool requeue = false,
            const String& name = "");

    //colorutils
    RGBWWColorUtils colorutils;

    void pauseAnimation(const ChannelList& channels = ChannelList());
    void continueAnimation(const ChannelList& channels = ChannelList());

    void clearAnimationQueue(const ChannelList& channels = ChannelList());
    void skipAnimation(const ChannelList& channels = ChannelList());

    virtual void onAnimationFinished(const String& name, bool requeued);
    void animationFinished(const String& name, bool requeued);

    ColorMode getMode() const {
        Guard guard;
        return _mode;
    }

    /* 

        reading the new dim curve from the constexpr built lookup table. 
        This is a pure C++20 style implementation that avoids any runtime overhead and is fully constexpr evaluated at compile time.

    */
    
    int getDimCurveValue(int val) const {
        // 1. Efficient compile-time constant bounds check (0 runtime overhead for TableSize)
        if (val < 0 || val >= static_cast<int>(TableSize)) {
            return 0;
        }

        // ESP8266 requires explicit flash reads; other Sming targets map rodata directly.
#ifdef ARCH_ESP8266
        if (sizeof(TableType) == sizeof(uint8_t)) {
            return pgm_read_byte(&RGBWW_dim_curve[val]);
        }
        return pgm_read_word(&RGBWW_dim_curve[val]);
#else
        return RGBWW_dim_curve[val];
#endif
    }
    

    PWMOutput* getPwmOutput() { return _pwm_output; }

    /**
     * Map a logical RAW channel value (0..RGBWWRawRange::maxValue()) to the 16-bit
     * output duty for RAW output, bypassing brightness correction and the dimming curve.
     */
    int getPwmDutyForChannel(int pwmChannel, int value) const;

private:
    void renderOutput(ChannelOutput& output, bool linear);
    static int linearPwmDuty(int value);
    friend class RGBWWLedService;
    bool render(uint32_t steps = 1);
    void setMode(ColorMode mode);
    bool _rendering = false;
#ifdef ARCH_ESP32
    uint32_t _serviceId = 0;
    uint32_t _serviceIntervalUs = RGBWW_MINTIMEDIFF_US;
    uint32_t _serviceSteps = 0;
    int64_t _nextFrameUs = 0;
    int64_t _frameEndUs = 0;
    uint8_t _frameFadeMask = 0;
    bool _serviceFinished = false;
    bool _frameFinished = false;
    bool _serviceUpdated = false;
    ServiceCallback _serviceCallback = nullptr;
    void* _serviceArgument = nullptr;
    HashMap<String, bool> _frameNotifications;
    HashMap<String, bool> _notifications;
#endif
    typedef HashMap<CtrlChannel, RGBWWAnimatedChannel*> ChannelGroup;

        static constexpr size_t MAX_ANIMATION_CHANNELS = 9;
        void clearAnimationChannels();
        bool configureAnimationChannels(LightType lightType, RGBWW_CHANNELS singleChannel);
        RGBWWAnimatedChannel* createAnimationChannel(ChannelGroup& group, CtrlChannel channel, int pwmChannel = -1);
        void bindAnimationChannel(ChannelGroup& group, CtrlChannel channel, RGBWWAnimatedChannel* animationChannel);
        void ensureDefaultAnimationChannels();

    bool pushAnimSetAndStay(const Optional<AbsOrRelValue>& val, int time, QueuePolicy queuePolicy, CtrlChannel ch, bool requeue, const String& name);
    bool pushAnimTransition(const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& ramp, QueuePolicy queuePolicy, CtrlChannel ch, bool requeue,
            const String& name);
    bool pushAnimTransition(const AbsOrRelValue& from, const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& ramp, QueuePolicy queuePolicy, CtrlChannel ch,
            bool requeue, const String& name);
    bool pushAnimTransitionCircularHue(const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& ramp, int direction, QueuePolicy queuePolicy, CtrlChannel ch,
            bool requeue, const String& name);
    bool pushAnimTransitionCircularHue(const AbsOrRelValue& from, const Optional<AbsOrRelValue>& val, const RampTimeOrSpeed& ramp, int direction,
            QueuePolicy queuePolicy, CtrlChannel ch, bool requeue, const String& name);

    /**
     * Dispatches an animation to the apropriate channel group. Will not dispatch if ch is not part of the channel list
     */
    bool dispatchAnimation(RGBWWLedAnimation* pAnim, CtrlChannel ch, QueuePolicy queuePolicy, const ChannelList& channels = ChannelList());

    bool processChannelGroup(const ChannelGroup& cg, uint32_t steps);
    void getAnimChannelHsvColor(HSVCT& c);
    void getAnimChannelRawOutput(ChannelOutput& o);
    void callForChannels(const ChannelGroup& group, void (RGBWWAnimatedChannel::*fnc)(), const ChannelList& channels = ChannelList());

    ChannelOutput _current_output;
    HSVCT _current_color;

    PWMOutput* _pwm_output;

    ChannelGroup _animChannelsHsv;
    ChannelGroup _animChannelsRaw;
        std::array<RGBWWAnimatedChannel*, MAX_ANIMATION_CHANNELS> _ownedAnimationChannels{};
        uint8_t _ownedAnimationChannelCount = 0;
        LightType _lightType = LightType::RGBWWCW;
        RGBWW_CHANNELS _singleChannel = RGBWW_CHANNELS::WW;
        bool _animationChannelsConfigured = false;

protected:
    ColorMode _mode = ColorMode::Hsv;
};
