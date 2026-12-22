extends Node3D

# Use the same XR viewport setup as Grid Room, without its game or hand models.
func _ready() -> void:
	var xr := XRServer.find_interface("OpenXR") as OpenXRInterface
	if not xr or (not xr.is_initialized() and not xr.initialize()):
		push_error("Grid Room requires an OpenXR runtime. Launch with --xr-mode on.")
		get_tree().quit(1)
		return

	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var viewport := get_viewport()
	viewport.use_xr = true
	viewport.vrs_mode = Viewport.VRS_XR
	print("Grip test | level=", xr.foveation_level, " dynamic=", xr.foveation_dynamic,
			" subsampled=", xr.foveation_with_subsampled_images, " vrs=", viewport.vrs_mode)
