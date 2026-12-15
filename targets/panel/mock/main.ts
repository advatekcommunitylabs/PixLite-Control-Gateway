// One ordered application entry shared by the device and Simulator builds.
import './icons.ts';
import model from './model.ts';
import './app.ts';

// The simulator and offline preview use fixtures. The installed panel does not.
if (!__PANEL_PROFILE__) window.TouchMockModel = model;
