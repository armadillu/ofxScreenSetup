//
//  ofxScreenSetup.h
//  BaseApp
//
//  Created by Oriol Ferrer Mesià on 03/07/14.
//
//

#ifndef __BaseApp__ofxScreenSetup__
#define __BaseApp__ofxScreenSetup__

#ifndef TARGET_OF_IOS

#include "ofMain.h"


/*
 
 To Use this:
 
 ofxScreenSetup ss;
 ss.setup(400, 300, WINDOWED); //this defines the Aspect ratio of your project

 //implement callback
 void myApp::setupChanged(ofxofxScreenSetupArg &arg){}

 //add screen changed listener
 ofAddListener(ss.setupChanged, this, &myApp::setupChanged);

 //if you have OFX_REMOTE_UI
 ofxScreenSetup::ScreenMode & screenMode = ss.getCurrentScreenMode();
 OFX_REMOTEUI_SERVER_SHARE_ENUM_PARAM(screenMode, ofxScreenSetup::FULL_ALL_MONITORS, ofxScreenSetup::NUM_SCREEN_MODES - 1, ss.getModeNames());

 //if you want to bind to a key
 ss.cycleToNextScreenMode();

 */


class ofxScreenSetup{

public:

	// WINDOWED and BORDERLESS_ONE_MONITOR_HALF_H use native window decorations.
	enum ScreenMode{
		FULL_ALL_MONITORS = 0,
		FULL_ONE_MONITOR,
		BORDERLESS_ONE_MONITOR_W,
		BORDERLESS_ONE_MONITOR_H,
		BORDERLESS_ONE_MONITOR_HALF_H, // Decorated window centered at half the height of the primary monitor.
		BORDERLESS_ALL_MONITORS_FIT_TO_W,
		BORDERLESS_ALL_MONITORS_FILL_COMMON_HEIGHT, // Full desktop width within the monitors' shared vertical range.
		BORDERLESS_NATIVE_SIZE, // Configured base size at the primary monitor's origin.
		WINDOWED, // Decorated window at the configured base size and saved position.
		MONITOR_2,
		MONITOR_3,
		MONITOR_4,
		NUM_SCREEN_MODES //NOT to be used
	};

	struct ScreenSetupArg{
		int newWidth;
		int newHeight;
		int oldHeight;
		int oldWidth;
		ScreenMode newMode;
		ScreenMode oldMode;
		ofxScreenSetup * who;
	};

	// Optional Win32 offsets for manually positioned borderless windows.
	struct WindowEdgePaddingConfig {
		int xPadding;
		int yOffset;
		WindowEdgePaddingConfig() {
			xPadding = yOffset = 0;
		}

		WindowEdgePaddingConfig(int xp, int ypad) {
			xPadding = xp;
			yOffset = ypad;
		}
	};

	ofxScreenSetup() = default;

	// Base dimensions are in framebuffer pixels. Pass a padding preset explicitly for legacy Win32 offsets.
	void setup(	float baseWidth, 
				float baseHeight, 
				ScreenMode mode,
				WindowEdgePaddingConfig padding = WindowEdgePaddingConfig(),
				#ifdef _DEBUG
				bool allowFullscreenDebug = true //if true, you can still atl+tab to VS on windows when a breakpoints hits
				#else							 //but the windows menubar is sometimes on top of the window (so true is only good for debug)														
				bool allowFullscreenDebug = false
				#endif
	);

	void setScreenMode(ScreenMode m);

	std::vector<std::string> static getModeNames();
	static std::string stringForMode(const ScreenMode &);

	void cycleToNextScreenMode();
	void drawDebug(); //draws a clear pattern showing all the screen pixels

	ScreenMode & getCurrentScreenMode(){return currentMode;}

	ofEvent<ScreenSetupArg>	setupChanged;

	// Monitor rectangles in GLFW screen coordinates, relative to the desktop bounds by default.
	static std::vector<ofRectangle> getAllMonitors(bool fixOrigin = true);


	ScreenMode currentMode = WINDOWED;

	static WindowEdgePaddingConfig windows7ClassicThemePad;
	static WindowEdgePaddingConfig windows7NormalThemePad;
	static WindowEdgePaddingConfig windows10Pad;

private:

	bool applyScreenMode(ScreenMode mode);
#ifdef TARGET_OSX
	void setMacWindowLevel(void * cocoaWindow, bool raise);
	long previousMacWindowLevel = 0;
	bool macWindowLevelRaised = false;
#endif

	ScreenMode appliedMode = WINDOWED;
	bool inited = false;
	bool applyingMode = false;
	bool windowedStateSaved = false;
	int windowedX = 0, windowedY = 0;
#ifdef TARGET_WIN32
	int previousWindowFloating = 0;
#endif
	float baseW = 0, baseH = 0;
	int currentW = 0, currentH = 0;

	WindowEdgePaddingConfig paddingConfig;
	bool fullscreenDebugMode = false; // Whether Win32 borderless windows allow other apps above them.

};

#else
	#error ofxScreenSetup only makes sense when using GLFW windows
#endif
#endif /* defined(__BaseApp__ofxScreenSetup__) */
