class_name RtsCamera
extends RefCounted
## 전장 좌표(m, double) 카메라. GDScript float 는 64비트이므로 원점은 double 로 유지된다.
## 렌더 좌표 = (전장 - 카메라 원점) / 미터당픽셀, y 는 북쪽이 위가 되도록 뒤집는다.

const MIN_MPP := 40.0
const MAX_MPP := 9000.0

var center_x: float = 0.0
var center_y: float = 0.0
var meters_per_pixel: float = 3000.0
var viewport_size: Vector2 = Vector2(1600, 900)


func world_to_screen(x: float, y: float) -> Vector2:
	return Vector2((x - center_x) / meters_per_pixel, -(y - center_y) / meters_per_pixel) + viewport_size * 0.5


## 렌더링과 같은 원점·스케일로 역변환한다.
func screen_to_world(screen: Vector2) -> PackedFloat64Array:
	var rel := screen - viewport_size * 0.5
	return PackedFloat64Array([center_x + rel.x * meters_per_pixel, center_y - rel.y * meters_per_pixel])


func pan_pixels(delta: Vector2) -> void:
	center_x -= delta.x * meters_per_pixel
	center_y += delta.y * meters_per_pixel


func zoom_at(screen: Vector2, factor: float) -> void:
	var before := screen_to_world(screen)
	meters_per_pixel = clampf(meters_per_pixel * factor, MIN_MPP, MAX_MPP)
	var after := screen_to_world(screen)
	center_x += before[0] - after[0]
	center_y += before[1] - after[1]


func clamp_to(bounds: PackedFloat64Array) -> void:
	center_x = clampf(center_x, bounds[0], bounds[0] + bounds[2])
	center_y = clampf(center_y, bounds[1], bounds[1] + bounds[2])


func half_extent_pixels() -> Vector2:
	return viewport_size * 0.5
