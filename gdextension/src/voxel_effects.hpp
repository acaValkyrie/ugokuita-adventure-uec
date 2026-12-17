#pragma once

#include <godot_cpp/classes/node3d.hpp>

namespace godot::voxel_effects {

void emit_chips(Node3D *parent, Vector3 point);
void emit_explosion(Node3D *parent, Vector3 point);

}
