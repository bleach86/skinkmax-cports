#ifndef __I_INPUT_TTY__
#define __I_INPUT_TTY__
// The console the game runs on: its keyboard, and the mouse
void I_InitInput(void);
void I_GetEvent(void);
void I_ShutdownConsole(void);

// i_mouse_evdev.c's
void I_InitMouse(void);
void I_ReadMouse(void);
#endif /* #ifndef __I_INPUT_TTY__ */