import cv2
import numpy as np

def image_to_raster_pattern(img_path, show = False, out_shape = (240,180)):
    img = cv2.imread(img_path)
    img = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    img = cv2.resize(img, out_shape)
    
    if show: show_img(img)
    print(img.shape)
    ys, xs = np.mgrid[0:out_shape[1], 0:out_shape[0]]
    return xs.flatten(), ys.flatten(), img.flatten()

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
    x,y,z = image_to_raster_pattern(img_path)
    recon(x,y,z, True)
