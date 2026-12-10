class_name OrbatPanel
extends Tree
## 편제 트리 탐색. 펼칠 때 자식 항목을 만들어 대규모 편제에서도 가볍게 유지한다.
## 일시정지 중에도 동작한다.

signal unit_selected(unit: int)
signal unit_focused(unit: int)

const STATUS_TEXT := {
	"individual": "개별",
	"aggregate": "집계 대표",
	"inside_aggregate": "집계 중",
	"formation": "편제",
}

var sim: RtsSim
var _items: Dictionary = {}  # unit -> TreeItem
var _suppress_signal := false


func setup(p_sim: RtsSim) -> void:
	sim = p_sim
	columns = 2
	column_titles_visible = true
	set_column_title(0, "편제")
	set_column_title(1, "상태")
	set_column_expand(1, false)
	set_column_custom_minimum_width(1, 76)
	hide_root = true
	item_collapsed.connect(_on_item_collapsed)
	item_selected.connect(_on_item_selected)
	item_activated.connect(_on_item_activated)
	rebuild()


func rebuild() -> void:
	clear()
	_items.clear()
	var root := create_item()
	for unit in sim.get_roots():
		_add_item(root, unit)


func _add_item(parent: TreeItem, unit: int) -> TreeItem:
	var item := create_item(parent)
	item.set_text(0, sim.get_unit_label(unit))
	item.set_metadata(0, unit)
	item.collapsed = true
	_items[unit] = item
	if sim.get_children(unit).size() > 0:
		create_item(item).set_metadata(0, -1)  # 펼침 표시용 자리 표시자
	_refresh_status(item)
	return item


func _on_item_collapsed(item: TreeItem) -> void:
	if item.collapsed:
		return
	var first := item.get_first_child()
	if first != null and first.get_metadata(0) == -1:
		first.free()
		for child in sim.get_children(item.get_metadata(0)):
			_add_item(item, child)


func _on_item_selected() -> void:
	if _suppress_signal:
		return
	var item := get_selected()
	if item != null and item.get_metadata(0) >= 0:
		unit_selected.emit(item.get_metadata(0))


func _on_item_activated() -> void:
	var item := get_selected()
	if item != null and item.get_metadata(0) >= 0:
		unit_focused.emit(item.get_metadata(0))


## 지도에서 선택한 부대를 트리에서 펼쳐 보여준다.
func reveal(unit: int) -> void:
	if unit < 0:
		deselect_all()
		return
	var chain: Array[int] = []
	var cursor := unit
	while cursor >= 0:
		chain.push_front(cursor)
		cursor = sim.get_unit_info(cursor)["parent"]
	for u in chain:
		if not _items.has(u):
			return
		var item: TreeItem = _items[u]
		if u != unit and item.collapsed:
			item.collapsed = false  # item_collapsed 시그널로 자식이 채워진다
	_suppress_signal = true
	var target: TreeItem = _items[unit]
	target.select(0)
	scroll_to_item(target)
	_suppress_signal = false


## 보이는 항목의 상태 열만 갱신한다.
func refresh_visible() -> void:
	for unit in _items:
		var item: TreeItem = _items[unit]
		if item.get_parent() == null or item.get_parent() == get_root() or not item.get_parent().collapsed:
			_refresh_status(item)


func _refresh_status(item: TreeItem) -> void:
	var info := sim.get_unit_info(item.get_metadata(0))
	item.set_text(1, STATUS_TEXT.get(info["status"], "?"))
	var col := Color(0.6, 0.85, 1.0) if info["side"] == 0 else Color(1.0, 0.65, 0.65)
	item.set_custom_color(0, col)
