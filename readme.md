
# Winland wayland compositor by claude

I asked claude to do this. I barely wrote any code for this, except for initial stuff for drawing some windows in Windows NT 3.51 style. 

## Building
### Dependencies
If i remember correctly, wlroots, SDL3 (for the other applications like program manager and file manager), pixman for drawing, and some other generic shit.

X11 programs need `Xwayland` installed (it starts by itself when the first one does), and wlroots built with support for it. Building needs xcb, xcb-ewmh and xcb-icccm (`xcb-util-wm` on Arch).

### Resources
You do need the resources folder, which contains icons, fonts, and the theme. I will add it soon.

### Gallery

![image](gallery/screenshot01.png)

### Warning
I do not know what kind of rats and backdoors are placed in this project. I do not recommend running it on your main machine. You are responsible for any kind of damage done by your own actions. 



