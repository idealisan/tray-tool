package main

import (
	"bytes"
	"image"
	"image/color"
	"image/draw"
	"image/png"
)

// makeFolderPNG draws a simple folder icon and returns its PNG bytes.
func makeFolderPNG() []byte {
	const size = 32
	img := image.NewRGBA(image.Rect(0, 0, size, size))
	draw.Draw(img, img.Bounds(), &image.Uniform{color.RGBA{0, 0, 0, 0}}, image.Point{}, draw.Src)

	// Folder body and tab.
	body := image.Rect(3, 9, 29, 27)
	draw.Draw(img, body, &image.Uniform{color.RGBA{230, 180, 70, 255}}, image.Point{}, draw.Src)
	tab := image.Rect(3, 6, 15, 10)
	draw.Draw(img, tab, &image.Uniform{color.RGBA{200, 150, 50, 255}}, image.Point{}, draw.Src)
	// Highlight stripe.
	draw.Draw(img, image.Rect(3, 9, 29, 12), &image.Uniform{color.RGBA{250, 205, 100, 255}}, image.Point{}, draw.Src)

	return encodePNG(img)
}

// makeFilePNG draws a simple document icon and returns its PNG bytes.
func makeFilePNG() []byte {
	const size = 32
	img := image.NewRGBA(image.Rect(0, 0, size, size))
	draw.Draw(img, img.Bounds(), &image.Uniform{color.RGBA{0, 0, 0, 0}}, image.Point{}, draw.Src)

	// Page with a folded corner.
	page := image.Rect(7, 4, 25, 28)
	draw.Draw(img, page, &image.Uniform{color.RGBA{235, 238, 242, 255}}, image.Point{}, draw.Src)
	fold := image.Rect(19, 4, 25, 10)
	draw.Draw(img, fold, &image.Uniform{color.RGBA{200, 205, 212, 255}}, image.Point{}, draw.Src)
	// Text lines.
	line := color.RGBA{120, 130, 145, 255}
	for y := 13; y <= 23; y += 4 {
		draw.Draw(img, image.Rect(10, y, 22, y+1), &image.Uniform{line}, image.Point{}, draw.Src)
	}

	return encodePNG(img)
}

// makeTrayPNG draws the tray icon: a small folder on transparent background.
func makeTrayPNG() []byte {
	return makeFolderPNG()
}

func encodePNG(img image.Image) []byte {
	var buf bytes.Buffer
	if err := png.Encode(&buf, img); err != nil {
		return nil
	}
	return buf.Bytes()
}
