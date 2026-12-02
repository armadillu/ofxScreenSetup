//
//  ofxScreenSetup.cpp
//  BaseApp
//
//  Created by Oriol Ferrer Mesià on 03/07/14.
//
//

#include "ofxScreenSetup.h"

#ifndef TARGET_OF_IOS

#define AUTO_CASE_CREATE(a) case a: return #a

#include "GLFW/glfw3.h"
#include "ofAppGLFWWindow.h"

#include <algorithm>
#include <cmath>
#include <limits>

#ifdef TARGET_OSX
#include <CoreGraphics/CGWindowLevel.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

ofxScreenSetup::WindowEdgePaddingConfig ofxScreenSetup::windows7ClassicThemePad = WindowEdgePaddingConfig(4, 23);
ofxScreenSetup::WindowEdgePaddingConfig ofxScreenSetup::windows7NormalThemePad = WindowEdgePaddingConfig(8, 30);
ofxScreenSetup::WindowEdgePaddingConfig ofxScreenSetup::windows10Pad = WindowEdgePaddingConfig(8, 31);

void ofxScreenSetup::setup(float baseWidth, float baseHeight, ScreenMode mode, WindowEdgePaddingConfig padding, bool allowFullscreenDebug){
	baseW = baseWidth;
	baseH = baseHeight;
	paddingConfig = padding;
	fullscreenDebugMode = allowFullscreenDebug;
	setScreenMode(mode);
}

std::vector<std::string> ofxScreenSetup::getModeNames(){
	static std::vector<std::string> screenModeNames;
	if(screenModeNames.size() == 0){
		for(unsigned int i = 0; i < NUM_SCREEN_MODES; i++){
			screenModeNames.push_back(stringForMode(static_cast<ofxScreenSetup::ScreenMode>(i)));
		}
	}
	return screenModeNames;
}


void ofxScreenSetup::cycleToNextScreenMode(){
	if(applyingMode){
		return;
	}
	for(int step = 1; step <= NUM_SCREEN_MODES; ++step){
		const auto candidate = ScreenMode((appliedMode + step) % NUM_SCREEN_MODES);
		if(applyScreenMode(candidate)){
			return;
		}
	}
}


std::string ofxScreenSetup::stringForMode(const ScreenMode & m){

	switch (m) {
		AUTO_CASE_CREATE(FULL_ALL_MONITORS);
		AUTO_CASE_CREATE(FULL_ONE_MONITOR);
		AUTO_CASE_CREATE(BORDERLESS_ONE_MONITOR_W);
		AUTO_CASE_CREATE(BORDERLESS_ONE_MONITOR_H);
		AUTO_CASE_CREATE(BORDERLESS_ONE_MONITOR_HALF_H);
		AUTO_CASE_CREATE(BORDERLESS_ALL_MONITORS_FIT_TO_W);
		AUTO_CASE_CREATE(BORDERLESS_ALL_MONITORS_FILL_COMMON_HEIGHT);
		AUTO_CASE_CREATE(BORDERLESS_NATIVE_SIZE);
		AUTO_CASE_CREATE(WINDOWED);
		AUTO_CASE_CREATE(MONITOR_2);
		AUTO_CASE_CREATE(MONITOR_3);
		AUTO_CASE_CREATE(MONITOR_4);
		default: return "ERROR!";
	}
}

void ofxScreenSetup::drawDebug() {

	ofPushStyle();
	ofClear(0, 0, 0, 255);
	ofSetLineWidth(5);
	ofSetColor(255);
	ofDrawLine(0, 0, ofGetWidth(), ofGetHeight());
	ofDrawLine(ofGetWidth(), 0, 0, ofGetHeight());
	ofDrawLine(ofGetWidth()/2, 0, ofGetWidth()/2, ofGetHeight());
	ofDrawLine(0, ofGetHeight()/2, ofGetWidth(), ofGetHeight()/2);
	ofNoFill();
	ofSetCircleResolution(128);
	ofDrawCircle(ofGetWidth() / 2, ofGetHeight() / 2, MIN(ofGetWidth(), ofGetHeight()) / 2);
	ofDrawCircle(ofGetWidth() / 2, ofGetHeight() / 2, MAX(ofGetWidth(), ofGetHeight()) / 2);
	ofSetLineWidth(1);
	ofDrawRectangle(ofGetNativeViewport());
	ofFill();
	ofSetColor(255, 0, 0);
	float s = 100;
	ofDrawRectangle(0, 0, s, s);
	ofDrawRectangle(ofGetWidth() - s, 0, s, s);
	ofDrawRectangle(0, ofGetHeight() - s, s, s);
	ofDrawRectangle(ofGetWidth() - s, ofGetHeight() - s, s, s);
	ofSetColor(255);
	ofNoFill();
	ofDrawRectangle(0, 0, s, s);
	ofDrawRectangle(ofGetWidth() - s, 0, s, s);
	ofDrawRectangle(0, ofGetHeight() - s, s, s);
	ofDrawRectangle(ofGetWidth() - s, ofGetHeight() - s, s, s);
	ofFill();
	std::string msg = stringForMode(currentMode) + " : " + ofToString(currentW) + " x " + ofToString(currentH);
	float scaleUp = 4;
	int xoff = scaleUp * (msg.size() / 2 * 8); //centering it on screen
	int yoff = 12 * 0.5;
	ofPushMatrix();
	ofTranslate(ofGetWidth() / 2 - xoff, ofGetHeight() / 2 + yoff);
	ofScale(scaleUp, scaleUp);
	ofSetDrawBitmapMode(OF_BITMAPMODE_MODEL);
	ofDrawBitmapStringHighlight(msg, 0, 0, ofColor::limeGreen, ofColor::black);
	ofPopMatrix();
	ofPopStyle();

}


namespace {

std::vector<ofRectangle> getMonitorBounds(GLFWmonitor ** monitors, int count){
	std::vector<ofRectangle> bounds;
	bounds.reserve(count);
	for(int i = 0; i < count; ++i){
		const auto * mode = glfwGetVideoMode(monitors[i]);
		if(!mode){
			return {};
		}
		int x, y;
		glfwGetMonitorPos(monitors[i], &x, &y);
		bounds.emplace_back(x, y, mode->width, mode->height);
	}
	return bounds;
}

ofRectangle getDesktopBounds(const std::vector<ofRectangle> & monitors){
	if(monitors.empty()){
		return {};
	}
	auto desktop = monitors.front();
	for(const auto & monitor : monitors){
		desktop = desktop.getUnion(monitor);
	}
	return desktop;
}

int getWindowMonitorIndex(GLFWwindow * window, GLFWmonitor ** monitors,
                          const std::vector<ofRectangle> & bounds, bool canPosition){
	if(auto * monitor = glfwGetWindowMonitor(window)){
		const auto end = monitors + bounds.size();
		const auto found = std::find(monitors, end, monitor);
		return found == end ? 0 : int(found - monitors);
	}
	if(!canPosition){
		return 0;
	}

	int x, y, width, height;
	glfwGetWindowPos(window, &x, &y);
	glfwGetWindowSize(window, &width, &height);
	const ofRectangle windowBounds(x, y, width, height);
	float largestArea = 0;
	int selected = 0;
	for(int i = 0; i < int(bounds.size()); ++i){
		const auto overlap = bounds[i].getIntersection(windowBounds);
		const float area = overlap.width * overlap.height;
		if(area > largestArea){
			largestArea = area;
			selected = i;
		}
	}
	return selected;
}

bool validSize(double width, double height){
	constexpr int maxSize = std::numeric_limits<int>::max();
	return width >= 1 && height >= 1 && width <= maxSize && height <= maxSize;
}

} // namespace


std::vector<ofRectangle> ofxScreenSetup::getAllMonitors(bool fixOrigin){
	const auto * window = dynamic_cast<ofAppGLFWWindow *>(ofGetWindowPtr());
	if(!window){
		return {};
	}

	int count = 0;
	auto ** monitors = glfwGetMonitors(&count);
	auto bounds = getMonitorBounds(monitors, count);
	if(fixOrigin){
		const auto desktop = getDesktopBounds(bounds);
		for(auto & monitor : bounds){
			monitor.x -= desktop.x;
			monitor.y -= desktop.y;
		}
	}
	return bounds;
}


void ofxScreenSetup::setScreenMode(ScreenMode mode){
	if(!applyingMode && !applyScreenMode(mode)){
		currentMode = appliedMode;
	}
}


#ifdef TARGET_OSX
struct ofxScreenSetup::MacWindowLevel {
	explicit MacWindowLevel(const std::shared_ptr<ofAppGLFWWindow> & target)
	: window(target)
	, glfwWindow(target->getGLFWWindow())
	, focusListener(target->events().windowFocusChanged.newListener([this](bool & focused){
		setFocused(focused);
	}, OF_EVENT_ORDER_BEFORE_APP)){}

	~MacWindowLevel(){
		focusListener.unsubscribe();
		setFocused(false);
	}

	void setFocused(bool focused){
		const auto target = window.lock();
		if(!target || target->getGLFWWindow() != glfwWindow || focused == raised){
			return;
		}

		// Use the Objective-C runtime to access NSWindow from this C++ source.
		const auto getLevel = reinterpret_cast<long (*)(void *, SEL)>(objc_msgSend);
		const auto setLevel = reinterpret_cast<void (*)(void *, SEL, long)>(objc_msgSend);
		const auto cocoaWindow = target->getCocoaWindow();
		if(focused){
			previousLevel = getLevel(cocoaWindow, sel_registerName("level"));
		}
		raised = focused;
		const long level = raised ? CGWindowLevelForKey(kCGMainMenuWindowLevelKey) + 1 : previousLevel;
		setLevel(cocoaWindow, sel_registerName("setLevel:"), level);
	}

	bool tracks(GLFWwindow * target) const { return glfwWindow == target && !window.expired(); }

private:
	std::weak_ptr<ofAppGLFWWindow> window;
	GLFWwindow * const glfwWindow;
	long previousLevel = 0;
	bool raised = false;
	ofEventListener focusListener;
};
#endif


bool ofxScreenSetup::applyScreenMode(ScreenMode mode){
#ifdef TARGET_OSX
	const auto window = std::dynamic_pointer_cast<ofAppGLFWWindow>(ofGetCurrentWindow());
#else
	auto * window = dynamic_cast<ofAppGLFWWindow *>(ofGetWindowPtr());
#endif
	if(!window || !window->getGLFWWindow()){
		ofLogError("ofxScreenSetup") << "Screen modes require a GLFW window";
		return false;
	}
	auto * glfwWindow = window->getGLFWWindow();

	int count = 0;
	auto ** monitors = glfwGetMonitors(&count);
	const auto bounds = getMonitorBounds(monitors, count);
	if(mode != WINDOWED && bounds.empty()){
		ofLogError("ofxScreenSetup") << "No monitor bounds available for " << stringForMode(mode);
		return false;
	}

	bool canPosition = true;
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 4)
	canPosition = glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
#endif
	const bool usesDesktopBounds = mode == FULL_ALL_MONITORS
		|| mode == BORDERLESS_ALL_MONITORS_FIT_TO_W
		|| mode == BORDERLESS_ALL_MONITORS_FILL_COMMON_HEIGHT;
	const bool usesNumberedMonitor = mode >= MONITOR_2 && mode <= MONITOR_4;
	if(!canPosition && (usesDesktopBounds || mode == FULL_ONE_MONITOR || usesNumberedMonitor)){
		ofLogError("ofxScreenSetup") << stringForMode(mode) << " requires window positioning, which Wayland does not support";
		return false;
	}

	const bool windowed = mode == WINDOWED;
	const bool halfHeight = mode == BORDERLESS_ONE_MONITOR_HALF_H;
	const bool decorated = windowed || halfHeight;
	const bool usesBaseSize = windowed || mode == BORDERLESS_NATIVE_SIZE;
	const bool usesAspectRatio = mode >= BORDERLESS_ONE_MONITOR_W
		&& mode <= BORDERLESS_ALL_MONITORS_FIT_TO_W;
	if((usesBaseSize || usesAspectRatio) && !validSize(baseW, baseH)){
		ofLogError("ofxScreenSetup") << "Invalid configured window size for " << stringForMode(mode);
		return false;
	}

	const int monitorIndex = bounds.empty() ? 0 : getWindowMonitorIndex(glfwWindow, monitors, bounds, canPosition);
	const auto activeMonitor = bounds.empty() ? ofRectangle() : bounds[monitorIndex];
	const auto target = usesDesktopBounds ? getDesktopBounds(bounds) : activeMonitor;
	const double aspectRatio = usesAspectRatio ? double(baseW) / baseH : 1.0;
	int x = target.x;
	int y = target.y;
	double width = target.width;
	double height = target.height;
	switch(mode){
		case FULL_ALL_MONITORS:
		case FULL_ONE_MONITOR:
			break;
		case BORDERLESS_ONE_MONITOR_W:
			height = width / aspectRatio;
			break;
		case BORDERLESS_ONE_MONITOR_H:
			width = height * aspectRatio;
			break;
		case BORDERLESS_ONE_MONITOR_HALF_H:
			height = bounds.front().height * 0.5;
			width = height * aspectRatio;
			break;
		case BORDERLESS_ALL_MONITORS_FIT_TO_W:
			height = width / aspectRatio;
			break;
		case BORDERLESS_ALL_MONITORS_FILL_COMMON_HEIGHT:{
			float bottom = bounds.front().getMaxY();
			for(const auto & monitor : bounds){
				y = std::max(y, int(monitor.getMinY()));
				bottom = std::min(bottom, monitor.getMaxY());
			}
			height = bottom - y;
			break;
		}
		case BORDERLESS_NATIVE_SIZE:
			x = bounds.front().x;
			y = bounds.front().y;
			width = baseW;
			height = baseH;
			break;
		case WINDOWED:
			width = baseW;
			height = baseH;
			break;
		case MONITOR_2:
		case MONITOR_3:
		case MONITOR_4:{
			const int index = 1 + mode - MONITOR_2;
			if(index >= count){
				ofLogWarning("ofxScreenSetup") << stringForMode(mode) << " is unavailable";
				return false;
			}
			const auto & monitor = bounds[index];
			x = monitor.x;
			y = monitor.y;
			width = monitor.width;
			height = monitor.height;
			break;
		}
		default:
			ofLogError("ofxScreenSetup") << "Invalid screen mode " << int(mode);
			return false;
	}

	// Explicit Windows offsets are for the manually positioned borderless modes.
#ifdef TARGET_WIN32
	const bool usesLegacyPadding = usesAspectRatio || mode == BORDERLESS_NATIVE_SIZE
		|| (mode == FULL_ALL_MONITORS && count > 1);
	if(!decorated && usesLegacyPadding){
		x += paddingConfig.xPadding;
		y += paddingConfig.yOffset;
		width -= double(paddingConfig.xPadding) * 2;
		height -= double(paddingConfig.xPadding) + paddingConfig.yOffset;
	}
#endif
	if(!validSize(width, height)){
		ofLogWarning("ofxScreenSetup") << "No valid window bounds for " << stringForMode(mode);
		return false;
	}

	ScreenSetupArg arg;
	arg.oldMode = appliedMode;
	arg.newMode = mode;
	arg.oldHeight = ofGetHeight();
	arg.oldWidth = ofGetWidth();
	arg.who = this;

	// GLFW can synchronously trigger windowResized while applying the mode.
	applyingMode = true;
	ofSetFullscreen(false);
	int currentX = 0, currentY = 0;
	if(canPosition){
		glfwGetWindowPos(glfwWindow, &currentX, &currentY);
	}
	if(!windowed && !windowedStateSaved){
#ifdef TARGET_WIN32
		previousWindowFloating = glfwGetWindowAttrib(glfwWindow, GLFW_FLOATING);
#endif
		windowedX = currentX;
		windowedY = currentY;
		windowedStateSaved = true;
	}
	const bool monitorAttached = glfwGetWindowMonitor(glfwWindow) != nullptr;
	if(!monitorAttached && glfwGetWindowAttrib(glfwWindow, GLFW_MAXIMIZED)){
		glfwRestoreWindow(glfwWindow);
	}
	glfwSetWindowAttrib(glfwWindow, GLFW_DECORATED, decorated ? GLFW_TRUE : GLFW_FALSE);
#ifdef TARGET_WIN32
	if(!windowed || windowedStateSaved){
		glfwSetWindowAttrib(glfwWindow, GLFW_FLOATING, decorated ? previousWindowFloating : !fullscreenDebugMode);
	}
#endif
	if(windowed){
		x = windowedStateSaved ? windowedX : currentX;
		y = windowedStateSaved ? windowedY : currentY;
		if(!bounds.empty() && std::none_of(bounds.begin(), bounds.end(), [x, y](const ofRectangle & monitor){
			return x >= monitor.getMinX() && x < monitor.getMaxX()
				&& y >= monitor.getMinY() && y < monitor.getMaxY();
		})){
			x = activeMonitor.x + 40;
			y = activeMonitor.y + 40;
		}
	}

#ifdef TARGET_OSX
	const auto updateMacWindowLevel = [&]{
		if(!macWindowLevel || !macWindowLevel->tracks(glfwWindow)){
			macWindowLevel = std::make_shared<MacWindowLevel>(window);
		}
		macWindowLevel->setFocused(glfwGetWindowAttrib(glfwWindow, GLFW_FOCUSED) == GLFW_TRUE);
	};
	if(decorated || monitorAttached){
		macWindowLevel.reset();
	}else{
		updateMacWindowLevel();
	}
#endif
	const int initialScale = std::max(1, window->getPixelScreenCoordScale());
	int appliedWidth, appliedHeight;
	auto applyBounds = [&](int scale){
		appliedWidth = std::max(1, int(std::lround(width / (usesBaseSize ? scale : 1))));
		appliedHeight = std::max(1, int(std::lround(height / (usesBaseSize ? scale : 1))));
		if(halfHeight && canPosition){
			const auto & primary = bounds.front(); // GLFW lists the primary monitor first.
			int left = 0, top = 0, right = 0, bottom = 0;
			glfwGetWindowFrameSize(glfwWindow, &left, &top, &right, &bottom);
			x = int(primary.x) + (int(primary.width) - appliedWidth + left - right) / 2;
			y = int(primary.y) + (int(primary.height) - appliedHeight + top - bottom) / 2;
		}
		glfwSetWindowMonitor(glfwWindow, nullptr, x, y, appliedWidth, appliedHeight, GLFW_DONT_CARE);
	};
	applyBounds(initialScale);
	const int finalScale = std::max(1, window->getPixelScreenCoordScale());
	if((usesBaseSize && finalScale != initialScale) || (halfHeight && monitorAttached && canPosition)){
		// Moving displays can change the backing scale. Detaching can reveal the window frame.
		applyBounds(finalScale);
	}
#ifdef TARGET_OSX
	// GLFW resets the native window level when it detaches an exclusive fullscreen window.
	if(monitorAttached && !decorated){
		updateMacWindowLevel();
	}
#endif

	appliedMode = currentMode = mode;
	currentW = arg.newWidth = appliedWidth * finalScale;
	currentH = arg.newHeight = appliedHeight * finalScale;
	if(windowed){
		windowedStateSaved = false;
	}
	const bool notify = inited;
	inited = true;
	applyingMode = false;

	ofLogNotice("ofxScreenSetup") << "changed from " << stringForMode(arg.oldMode)
		<< " (" << arg.oldWidth << "x" << arg.oldHeight << ") to " << stringForMode(arg.newMode)
		<< " (" << arg.newWidth << "x" << arg.newHeight << ")";
	if(notify){
		ofNotifyEvent(setupChanged, arg, this);
	}
	return true;
}


#endif
