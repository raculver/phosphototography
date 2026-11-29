import cv2
import numpy as np

def image_to_raster_pattern(img_path, show = False, out_shape = (240,180), retrace = 0.1, final_retrace=0.1):
    orig_width, orig_height = out_shape
    img = cv2.imread(img_path)
    img = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    out_shape_retrace = np.array([orig_height, orig_width*1.1],dtype = int)
    retr_width = out_shape_retrace[1]
    img_onscreen = cv2.resize(img, out_shape)
    img = np.zeros(out_shape_retrace, dtype = img_onscreen.dtype)
    img[:orig_height,:orig_width] = img_onscreen
    #img = img_onscreen

    if show: show_img(img)
    print(img.shape)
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


def recon(xs, ys, zs, show = False):
    out_shape = (ys.max() + 1, xs.max() + 1)
    img = np.zeros(out_shape, dtype = zs.dtype)
    print(img.shape)
    [img.__setitem__((y,x),z) for x,y,z in zip(x,y,z)]

    if show: show_img(img)

if __name__ == "__main__":
    img_path = "data/typhoon.jpg"
    x,y,z = image_to_raster_pattern(img_path, show = True)
    recon(x,y,z, True)
