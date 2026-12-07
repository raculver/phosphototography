import cv2
import numpy as np
import serial
import struct
from time import sleep

Z_BYTES_SIZE = 18750; ## will use 3 bit numbers 18750 * 8 /3 = 50 kS

port_name = "COM4"

def image_to_raster_pattern(img_path, show = False, out_shape = (240,180), retrace = 0.1, final_retrace=0.1):
    orig_width, orig_height = out_shape
    img = cv2.imread(img_path)
    img = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    out_shape_retrace = np.array([orig_height, orig_width*1.1],dtype = int)
    retr_width = out_shape_retrace[1]
    img_onscreen = cv2.resize(img, out_shape)
    img = np.zeros(out_shape_retrace, dtype = img_onscreen.dtype)
    img[:orig_height,:orig_width] = img_onscreen

    if show: show_img(img)
    ys, xs = np.mgrid[0:orig_height, 0:retr_width]

    # deal with retracing samples
    x_retracing = xs>=orig_width
    xs[x_retracing] = 0 # whip back to x start
    ys[x_retracing] += 1
    ys[ys>=orig_height] = 0 # whip back to y start

    # final starting position retrace
    restart_retrace = np.zeros(int(final_retrace*orig_width))
    return np.hstack([xs.flatten(),restart_retrace]).astype(int), np.hstack([ys.flatten(),restart_retrace]).astype(int), np.hstack([img.flatten(),restart_retrace]).astype(img.dtype)

def show_img(img):
    cv2.imshow("", img)
    cv2.waitKey(0)
    cv2.destroyAllWindows()

def convert_8bit_to_3bit(z8):
    z3 = z8 // 32
    return z3
    
def convert_3bit_to_binary(z3_array):
    output = bytearray()
    bit_buffer = 0
    bits_used = 0
    
    for z3 in z3_array:
        bit_buffer |= z3 << bits_used           # put 3 bits in bit buffer
        bits_used += 3                          # keep count of bits used
        
        if (bits_used >= 8):                    # if we've reached a whole byte
            output.append(bit_buffer & 0xFF)    # AND the first 8 bits (255 in binary)
            bit_buffer >>= 8                    # wipe the byte we just stored
            bits_used -= 8                      # keep track of bits used
            
    if (bits_used > 0):                         # non-integer bytes occupied
        output.append(bit_buffer & 0xFF)        # load in the remaining values
        
    return output

def send_data(zbin, monitor = True):
    s = serial.Serial(port_name)
    s.baudrate = 115200;
    data_loaded = False
    msg=b""
    while((not data_loaded) or monitor):
        msg = s.readline()
        print(msg)
        if "Give length" in str(msg):
            print(".. Giving length ..")
            s.write(struct.pack('<I', len(zbin))) # send length as little endian
        if "Load data" in str(msg):
            print(".. Sending data ..")
            packet = bytearray(zbin)
            s.write(packet)
        if "Data loaded" in str(msg):
            data_loaded = True
        sleep(0.5)
    s.close()

def recon(xs, ys, zs, show = False):
    out_shape = (ys.max() + 1, xs.max() + 1)
    img = np.zeros(out_shape, dtype = zs.dtype)
    [img.__setitem__((y,x),convert_8bit_to_3bit(z)*32) for x,y,z in zip(x,y,z)]
    if show: show_img(img)

if __name__ == "__main__":    
    img_path = "data/typhoon.jpg"
    x,y,z = image_to_raster_pattern(img_path, show = False)
    #recon(x,y,z, True)
    
    z3 = convert_8bit_to_3bit(z)
    print(len(z), len(z3))
    zbin = convert_3bit_to_binary(z3)
    send_data (zbin)

