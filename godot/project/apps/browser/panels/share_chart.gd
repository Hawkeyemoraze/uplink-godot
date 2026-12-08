extends Control
## ReImagined (Godot front end): the share view's price graph (market_panel.gd), oldest month on the left.

const Tokens := preload("res://shell/theme/tokens.gd")

var prices: Array = []


func set_prices(p: Array) -> void:
	prices = p
	queue_redraw()


func _draw() -> void:
	var r := Rect2(Vector2.ZERO, size)
	draw_rect(r, Tokens.c("field"))
	draw_rect(r, Tokens.c("border"), false, 1.0)
	if prices.size() < 2:
		return
	var lo := float(prices.min())
	var hi := float(prices.max())
	if hi - lo < 1.0:
		hi = lo + 1.0
	var pad := 10.0
	var w := size.x - 2.0 * pad
	var h := size.y - 2.0 * pad
	var pts := PackedVector2Array()
	for i in prices.size():
		var x := pad + w * float(i) / float(prices.size() - 1)
		var y := pad + h * (1.0 - (float(prices[i]) - lo) / (hi - lo))
		pts.append(Vector2(x, y))
	var up: bool = int(prices[prices.size() - 1]) >= int(prices[0])
	draw_polyline(pts, Tokens.c("success") if up else Tokens.c("danger"), 2.0, true)
	for p in pts:
		draw_circle(p, 2.5, Tokens.c("text_dim"))
