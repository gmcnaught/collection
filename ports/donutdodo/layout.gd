# The CRT layout (Pinedra Collection's row on the game's page): run.sh names this script as one more autoload in the
# override.cfg it makes. A CRT hides the picture's first and last lines, and the game has the names above the scores on
# the first and a level's floor on the last. The score bar goes DONUT_HUD_DOWN lines down, all but the black strip behind
# it, and the whole picture DONUT_PICTURE_UP lines up, black below it. Nothing of the game's is changed: this moves nodes
# the game has made, after their own _ready().
extends Node

const PICTURE := Vector2(320, 240)

var hud_down := int(OS.get_environment("DONUT_HUD_DOWN"))
var picture_up := int(OS.get_environment("DONUT_PICTURE_UP"))


func _ready():
	get_tree().connect("node_added", self, "_node_added")
	# The tree places the picture in the window again whenever the window's size changes, and says so after
	get_tree().connect("screen_resized", self, "_place_picture")
	_place_picture()


func _place_picture():
	if picture_up == 0:
		return
	# Where the tree puts it: as large as the window lets it be at its own shape, in the middle
	var window := OS.window_size
	var line := min(window.x / PICTURE.x, window.y / PICTURE.y)
	var size := (PICTURE * line).floor()
	var at := ((window - size) / 2).round()
	at.y -= round(picture_up * line)
	get_tree().root.set_attach_to_screen_rect(Rect2(at, size))
	# What the picture leaves free, or an earlier picture would stay there
	VisualServer.black_bars_set_margins(int(at.x), int(max(at.y, 0)), int(at.x), int(window.y - at.y - size.y))


func _node_added(node: Node):
	if hud_down != 0 and node.name == "HUD" and node is Control:
		node.connect("ready", self, "_hud_ready", [node], CONNECT_ONESHOT)


func _hud_ready(hud: Control):
	hud.rect_position.y += hud_down
	var strip := hud.get_node_or_null("ColorRect") as Control
	if strip:
		strip.rect_position.y -= hud_down
