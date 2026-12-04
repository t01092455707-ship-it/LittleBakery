"""Exercise only our spawned hidden intro window, using real mouse/key messages."""
from pathlib import Path
import ctypes as c
from ctypes import wintypes as w
import os,subprocess,time,sys
from PIL import Image

root=Path(__file__).resolve().parents[1]
configuration=sys.argv[1] if len(sys.argv)>1 else 'Debug'
kernel=c.WinDLL('kernel32',use_last_error=True)
kernel.LoadLibraryExW.argtypes=[w.LPCWSTR,w.HANDLE,w.DWORD];kernel.LoadLibraryExW.restype=w.HMODULE
kernel.FindResourceW.argtypes=[w.HMODULE,c.c_void_p,c.c_void_p];kernel.FindResourceW.restype=w.HANDLE
kernel.FreeLibrary.argtypes=[w.HMODULE]
module=kernel.LoadLibraryExW(str(root/f'x64/{configuration}/DessertTycoon.exe'),None,0x22)
assert module,'cannot inspect executable resources'
try:
    assert not any(kernel.FindResourceW(module,c.c_void_p(i),c.c_void_p(10)) for i in (101,102,103)), 'source PNG remains embedded'
finally:kernel.FreeLibrary(module)
user=c.WinDLL('user32',use_last_error=True)
gdi=c.WinDLL('gdi32',use_last_error=True)
user.SendMessageW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM];user.SendMessageW.restype=c.c_ssize_t
user.GetClientRect.argtypes=[w.HWND,c.POINTER(w.RECT)]
user.GetWindowThreadProcessId.argtypes=[w.HWND,c.POINTER(w.DWORD)]
user.GetClassNameW.argtypes=[w.HWND,w.LPWSTR,c.c_int]
user.PrintWindow.argtypes=[w.HWND,w.HDC,w.UINT];user.PrintWindow.restype=w.BOOL
user.ShowWindow.argtypes=[w.HWND,c.c_int];user.UpdateWindow.argtypes=[w.HWND]
user.SetWindowPos.argtypes=[w.HWND,w.HWND,c.c_int,c.c_int,c.c_int,c.c_int,w.UINT]
gdi.CreateCompatibleDC.argtypes=[w.HDC];gdi.CreateCompatibleDC.restype=w.HDC
gdi.SelectObject.argtypes=[w.HDC,w.HANDLE];gdi.SelectObject.restype=w.HANDLE
gdi.DeleteObject.argtypes=[w.HANDLE];gdi.DeleteDC.argtypes=[w.HDC]
class Info(c.Structure):
    _fields_=[('size',w.DWORD),('width',w.LONG),('height',w.LONG),('planes',w.WORD),
              ('bits',w.WORD),('compression',w.DWORD),('image_size',w.DWORD),
              ('xppm',w.LONG),('yppm',w.LONG),('used',w.DWORD),('important',w.DWORD)]
gdi.CreateDIBSection.argtypes=[w.HDC,c.c_void_p,w.UINT,c.POINTER(c.c_void_p),w.HANDLE,w.DWORD]
gdi.CreateDIBSection.restype=w.HBITMAP
callback_type=c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
user.EnumWindows.argtypes=[callback_type,w.LPARAM]
env=os.environ.copy();env['LITTLE_BAKERY_TEST_HIDE_WINDOW']='1'
env.pop('LITTLE_BAKERY_TEXT_TITLE',None)
process=subprocess.Popen([str(root/f'x64/{configuration}/DessertTycoon.exe'),'--intro-preview'],
    env=env,creationflags=subprocess.CREATE_NO_WINDOW,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
hwnd=None
@callback_type
def find(handle,param):
    global hwnd
    pid=w.DWORD();user.GetWindowThreadProcessId(handle,c.byref(pid))
    name=c.create_unicode_buffer(128);user.GetClassNameW(handle,name,128)
    if pid.value==process.pid and name.value=='LittleBakeryIntro':hwnd=handle;return False
    return True
def capture():
    rect=w.RECT();assert user.GetClientRect(hwnd,c.byref(rect))
    width,height=rect.right,rect.bottom
    dc=gdi.CreateCompatibleDC(None);pixels=c.c_void_p()
    info=Info(c.sizeof(Info),width,-height,1,32,0,width*height*4,0,0,0,0)
    bitmap=gdi.CreateDIBSection(dc,c.byref(info),0,c.byref(pixels),None,0)
    if not bitmap:raise c.WinError(c.get_last_error())
    previous=gdi.SelectObject(dc,bitmap)
    try:
        if not user.PrintWindow(hwnd,dc,1):raise c.WinError(c.get_last_error())
        gdi.GdiFlush()
        return Image.frombytes('RGB',(width,height),c.string_at(pixels,width*height*4),'raw','BGRX')
    finally:
        gdi.SelectObject(dc,previous);gdi.DeleteObject(bitmap);gdi.DeleteDC(dc)
def key(code):
    user.SendMessageW(hwnd,0x100,code,0);user.SendMessageW(hwnd,0x101,code,0)
def click(x,y):
    rect=w.RECT();assert user.GetClientRect(hwnd,c.byref(rect))
    scale=min(rect.right/1120,rect.bottom/720)
    px=round((rect.right-1120*scale)/2+x*scale)
    py=round((rect.bottom-720*scale)/2+y*scale)
    point=px|(py<<16)
    user.SendMessageW(hwnd,0x200,0,point)
    user.SendMessageW(hwnd,0x202,0,point)
try:
    deadline=time.time()+15
    while not hwnd and time.time()<deadline:
        if process.poll() is not None:raise RuntimeError(process.communicate()[1].decode(errors='replace'))
        user.EnumWindows(find,0);time.sleep(.05)
    if not hwnd:raise RuntimeError('intro window missing')
    # Render the owned window outside the desktop without activating it.
    user.SetWindowPos(hwnd,None,-5000,-5000,0,0,0x15)
    user.ShowWindow(hwnd,4);user.UpdateWindow(hwnd)
    directory=root/'build'/'intro-window-test';directory.mkdir(parents=True,exist_ok=True)
    first=capture();first.save(directory/'opening.png')
    time.sleep(.45);moving=capture()
    assert moving.tobytes()!=first.tobytes(),'opening animation did not change'
    key(ord('X')) # skip the opening without moving the menu selection
    menu=capture();menu.save(directory/'title.png')
    assert menu.tobytes()!=moving.tobytes(),'opening skip did not show the main menu'
    key(0x28);key(0x0D) # down + Enter opens settings
    settings=capture();settings.save(directory/'settings.png')
    assert settings.tobytes()!=menu.tobytes(),'settings did not open'
    click(950,392) # motion off
    click(950,554) # back
    time.sleep(.2);still=capture();time.sleep(.4)
    assert capture().tobytes()==still.tobytes(),'motion off did not freeze the intro'
    click(950,362) # play
    assert process.wait(timeout=5)==0,'play action did not leave intro cleanly'
    print('PASS: no source PNG resources, ASCII intro, animation, keyboard settings, motion toggle, mouse play')
finally:
    if process.poll() is None:process.terminate();process.wait(timeout=5)
