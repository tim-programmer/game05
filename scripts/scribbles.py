"""Library to draw an antialiased line."""
# http://stackoverflow.com/questions/3122049/drawing-an-anti-aliased-line-with-thepython-imaging-library
# https://en.wikipedia.org/wiki/Xiaolin_Wu%27s_line_algorithm
import math
from PIL import Image, ImageDraw
import random

IMG_SIZE = (500, 200)
START = (50, IMG_SIZE[1] // 2 - 5)
END = (450, IMG_SIZE[1] // 2 + 5)

PERTURBATION_CHANCE = 0.2

def plot(draw, img, x, y, c, col, steep, dash_interval):
    """Draws an antiliased pixel on a line."""
    if steep:
        x, y = y, x
    if x < img.size[0] and y < img.size[1] and x >= 0 and y >= 0:
        c = c * (float(col[3]) / 255.0)
        p = img.getpixel((x, y))
        x = int(x)
        y = int(y)
        if dash_interval:
            d = dash_interval - 1
            if (x / dash_interval) % d == 0 and (y / dash_interval) % d == 0:
                return
        draw.point((x, y), fill=(
            int((p[0] * (1 - c)) + col[0] * c),
            int((p[1] * (1 - c)) + col[1] * c),
            int((p[2] * (1 - c)) + col[2] * c), 255))


def iround(x):
    """Rounds x to the nearest integer."""
    return ipart(x + 0.5)


def ipart(x):
    """Floors x."""
    return math.floor(x)


def fpart(x):
    """Returns the fractional part of x."""
    return x - math.floor(x)


def rfpart(x):
    """Returns the 1 minus the fractional part of x."""
    return 1 - fpart(x)


def draw_line_antialiased(draw, img, x1, y1, x2, y2, col, dash_interval=None):
    """Draw an antialised line in the PIL ImageDraw.

    Implements the Xialon Wu antialiasing algorithm.

    col - color
    """
    dx = x2 - x1
    if not dx:
        draw.line((x1, y1, x2, y2), fill=col, width=1)
        return

    dy = y2 - y1
    steep = abs(dx) < abs(dy)
    if steep:
        x1, y1 = y1, x1
        x2, y2 = y2, x2
        dx, dy = dy, dx
    if x2 < x1:
        x1, x2 = x2, x1
        y1, y2 = y2, y1
    gradient = float(dy) / float(dx)

    # handle first endpoint
    xend = round(x1)
    yend = y1 + gradient * (xend - x1)
    xgap = rfpart(x1 + 0.5)
    xpxl1 = xend    # this will be used in the main loop
    ypxl1 = ipart(yend)
    plot(draw, img, xpxl1, ypxl1, rfpart(yend) * xgap, col, steep, dash_interval)
    plot(draw, img, xpxl1, ypxl1 + 1, fpart(yend) * xgap, col, steep, dash_interval)
    intery = yend + gradient  # first y-intersection for the main loop

    # handle second endpoint
    xend = round(x2)
    yend = y2 + gradient * (xend - x2)
    xgap = fpart(x2 + 0.5)
    xpxl2 = xend    # this will be used in the main loop
    ypxl2 = ipart(yend)
    plot(draw, img, xpxl2, ypxl2, rfpart(yend) * xgap, col, steep, dash_interval)
    plot(draw, img, xpxl2, ypxl2 + 1, fpart(yend) * xgap, col, steep, dash_interval)

    # main loop
    for x in range(int(xpxl1 + 1), int(xpxl2)):
        plot(draw, img, x, ipart(intery), rfpart(intery), col, steep, dash_interval)
        plot(draw, img, x, ipart(intery) + 1, fpart(intery), col, steep, dash_interval)
        intery = intery + gradient
        if PERTURBATION_CHANCE > 0 and random.random() < PERTURBATION_CHANCE:
            intery += random.uniform(-1.0, 1.0)


# plot a limited quadratic Bezier segment
def plotQuadBezierSeg(draw, img, x0, y0, x1, y1, x2, y2, col, dash_interval=None):
    sx = x2-x1
    sy = y2-y1
    xx = x0-x1
    yy = y0-y1
    cur = xx * sy - yy * sx; # curvature

    # sign of gradient must not change
    assert(xx*sx <= 0 and yy*sy <= 0)

    steep = abs(sx) < abs(sy)

    if sx * sx + sy * sy > xx * xx + yy * yy:
        x2 = x0
        x0 = sx + x1
        y2 = y0
        y0 = sy + y1
        cur = -cur
    if (cur != 0):
        xx += sx
        sx = 1 if x0 < x2 else -1
        xx *= sx
        yy += sy
        sy = 1 if y0 < y2 else -1
        yy *= sy
        xy = 2 * xx * yy
        xx *= xx
        yy *= yy
        if cur * sx * sy < 0:
            xx = -xx
            yy = -yy
            xy = -xy
            cur = -cur
        dx = 4.0 * sy * cur * (x1 - x0) + xx - xy
        dy = 4.0 * sx * cur * (y0 - y1) + yy - xy
        xx += xx
        yy += yy
        err = dx + dy + xy
        while dy <= 0 and dx >= 0:
            #setPixel(x0, y0)
            if PERTURBATION_CHANCE > 0 and random.random() < PERTURBATION_CHANCE:
                y0 += random.uniform(-1.0, 1.0)
            plot(draw, img, x0, y0, 1, col, steep, dash_interval)
            if x0 == x2 and y0 == y2:
                return
            y1 = 2 * err < dx
            if 2 * err > dy:
                x0 += sx
                dx -= xy
                dy += yy
                err += dy
            if y1:
                y0 += sy
                dy -= xy
                dx += xx
                err += dx
    #plotLine(x0, y0, x2, y2)
    #draw_line_antialiased(draw, img, x0, y0, x2, y2, col, dash_interval)
    return x0, y0

def plotQuadBezier(draw, img, x0, y0, x1, y1, x2, y2, col, dash_interval=None):
   x = x0 - x1
   y = y0 - y1
   t = x0 - 2 * x1 + x2
   r = 0

   if x*(x2-x1) > 0:
      if y*(y2-y1) > 0:
         if abs((y0-2*y1+y2)/t*x) > abs(y):
            x0 = x2
            x2 = x+x1
            y0 = y2
            y2 = y+y1
      t = (x0-x1)/t
      r = (1-t)*((1-t)*y0+2.0*t*y1)+t*t*y2
      t = (x0*x2-x1*x1)*t/(x0-x1)
      x = math.floor(t+0.5)
      y = math.floor(r+0.5)
      r = (y1-y0)*(t-x0)/(x1-x0)+y0
      x1, y1 = plotQuadBezierSeg(draw, img, x0,y0, x,math.floor(r+0.5), x, y, col, dash_interval)
      r = (y1-y2)*(t-x2)/(x1-x2)+y2
      x = x0 = x1
      #x1 = x
      y0 = y = y1
      #y1 = math.floor(r+0.5)
   if (y0-y1)*(y2-y1) > 0:
      t = y0-2*y1+y2
      t = (y0-y1)/t
      r = (1-t)*((1-t)*x0+2.0*t*x1)+t*t*x2
      t = (y0*y2-y1*y1)*t/(y0-y1)
      x = math.floor(r+0.5)
      y = math.floor(t+0.5)
      r = (x1-x0)*(t-y0)/(y1-y0)+x0
      plotQuadBezierSeg(draw, img, x0,y0, math.floor(r+0.5),y, x,y, col, dash_interval)
      r = (x1-x2)*(t-y2)/(y1-y2)+x2
      x0 = x
      x1 = math.floor(r+0.5)
      y0 = y1 = y
   plotQuadBezierSeg(draw, img, x0, y0, x1, y1, x2, y2, col, dash_interval)

if __name__ == "__main__":
    img = Image.new("RGBA", IMG_SIZE, (255, 255, 255, 255))
    draw = ImageDraw.Draw(img, "RGBA")
    draw_line_antialiased(draw, img, START[0], START[1], END[0], END[1], (0, 0, 0, 255), dash_interval=10)

    plotQuadBezier(draw, img, 100, 150, 250, 50, 400, 150, (255, 0, 0, 255), dash_interval=5)

    img.save("scribbled_line.png")
    img.show()


# import numpy as np
# from PIL import Image, ImageDraw
# from noise import pnoise1
# import random

# # Parameters
# IMG_SIZE = (500, 200)
# START = (50, IMG_SIZE[1] // 2)
# END = (450, IMG_SIZE[1] // 2)
# N_PASSES = 5
# N_POINTS = 100
# JITTER_AMPLITUDE = 6

# def interpolate_points(start, end, n):
#     """Returns n points from start to end."""
#     return [(start[0] + (end[0] - start[0]) * i / (n - 1),
#              start[1] + (end[1] - start[1]) * i / (n - 1)) for i in range(n)]

# def get_perlin_offsets(n, amplitude, seed):
#     """Returns perlin noise offsets for n points."""
#     base = random.uniform(0, 100)
#     scale = 0.08 + random.uniform(0, 0.04)
#     return [amplitude * pnoise1(base + i * scale, repeat=1024, octaves=2) for i in range(n)]

# def scribble_line(draw, path_points, jitter_amplitude, thickness, color, alpha, seed=None):
#     n = len(path_points)
#     if seed is not None:
#         random.seed(seed)
#     offsets = get_perlin_offsets(n, jitter_amplitude, seed)
#     scribbled = []
#     for i, pt in enumerate(path_points):
#         # Direction: horizontal line, so perpendicular is vertical
#         new_pt = (pt[0], pt[1] + offsets[i])
#         scribbled.append(new_pt)
#     # Draw the scribbled line
#     for i in range(n - 1):
#         draw.line([scribbled[i], scribbled[i + 1]], fill=color + (alpha,), width=thickness)

# def main():
#     img = Image.new("RGBA", IMG_SIZE, (255, 255, 255, 255))
#     draw = ImageDraw.Draw(img, "RGBA")

#     path_points = interpolate_points(START, END, N_POINTS)

#     for i in range(N_PASSES):
#         color = (30, 30, 30)  # dark gray, can randomize for effect
#         thickness = random.randint(1, 2)
#         alpha = random.randint(80, 180)
#         seed = random.randint(0, 10000)
#         scribble_line(draw, path_points, JITTER_AMPLITUDE, thickness, color, alpha, seed=seed)

#     # Optional: add a main centerline
#     draw.line([START, END], fill=(80, 80, 80, 160), width=2)

#     img.save("scribbled_line.png")
#     img.show()

# if __name__ == "__main__":
#     main()