# The characters' pixels

![Captain America's face: the arcade, texel 2688 and the sprite as drawn](docs/sprites/cap_face.png)

The characters are CPS2-era art, drawn for a 384 by 224 screen with pixels 7 wide by 9 tall. The arcade stretches
them into its 640 by 480 frame, so each pixel of the art covers 5/3 of a frame pixel across and 15/7 down. Frame
pixels are whole, so the art's columns come out 1 or 2 pixels wide and its rows 2 or 3 tall, unevenly. That's what
the arcade puts out, so every emulator shows it too.

`sprites = texel` reads the art's own pixels instead of the frame's. At `resolution = 4.2` (2688 by 2016), each one
is a block exactly 7 wide and 9 tall, and the characters look the way their art was drawn.

Each picture shows the same spot three ways: the arcade's frame enlarged, the port at 2688 by 2016, and the sprite
as drawn (one block per pixel of the art).

![Ruby Heart](docs/sprites/ruby_face.png)
![Ryu](docs/sprites/ryu_face.png)
![B.B. Hood](docs/sprites/bbhood_face.png)
![Hulk](docs/sprites/hulk_face.png)

## In motion

Ryu's walk, eight frames of one cycle, arcade on top and texel below. On the arcade the uneven columns and rows
shift through the sprite as it moves. At 2688 by 2016 every frame keeps the art's blocks. First on its own, then
with the stage.

![Ryu's walk, the sprites alone](docs/sprites/walk_cycle.png)
![Ryu's walk with the stage](docs/sprites/walk_cycle_stage.png)

## The whole frame

With `scale = integer` the frame is shown pixel for pixel (a 4K screen has black bars). At 1920 by 1440, a pixel of
the art is 5 by 6 3/7: the columns are exact, but the rows blend where they meet. The stages stay smooth, drawn at
the same size.

![The arcade's frame, enlarged](docs/sprites/frame_arcade.png)
![2688 by 2016, pixel for pixel](docs/sprites/frame_texel.png)

Why 2688 by 2016? 4.2 times the frame is the smallest size where the art's pixels come out whole. The frame's own
pixels are only whole at whole multiples, so a size exact for both the art and the stages would be 21 times (13440 by
10080). 4.2 times is exact for the characters, and it fits a 4K screen.

## The grid

A character is drawn as several sprites. `texel_grid = shared` (the default) puts every sprite's corner on one grid
of the art's pixels, counted from the screen's corner, the way the art was laid out, so the parts meet as drawn. A
sprite can then sit up to half an art pixel (3.5 by 4.5 pixels at 2688 by 2016) from where the game put it. While the
stage scrolls smoothly, the characters move across it in steps of one art pixel, like sprites did on CPS2-era
hardware.

`texel_grid = object` keeps each sprite on its own grid, closer to where the game put it. But where two sprites meet,
they can be part of a pixel apart: a sliver of background, or a row 2 pixels short.

## The HUD

`hud = arcade` (the default) draws the timer, gauges, words and menus in the 640 by 480 frame's own pixels, as
blocks, like the arcade shows them. `smooth` filters them like the game does; `sharp` draws them like sprites.

![The timer four ways](docs/sprites/hud_timer.png)

## Settings

In `mvc2.cfg`, or F1's menu (SPRITES, HUD and PICTURE):

| Key          | Values                                              | Default  |
|--------------|-----------------------------------------------------|----------|
| `sprites`    | `sharp`, `texel`, `smooth`, `pixel`, `arcade`       | `sharp`  |
| `texel_grid` | `shared`, `object` (F1: "texel, own grids")         | `shared` |
| `hud`        | `arcade`, `smooth`, `sharp`                         | `arcade` |
| `resolution` | `auto`, `1` to `12` (`4.2` for 2688 by 2016)        | `auto`   |
| `scale`      | `aspect`, `integer`, `stretch`                      | `aspect` |

All of these need `renderer = gpu`. At `resolution = 1` the picture is the arcade's.
