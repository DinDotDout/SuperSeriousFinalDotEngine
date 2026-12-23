#include "renderer/shaders/shader_shared.h"
#include "renderer/modules/shaders/model_shared.h"

struct VSOutput {
  float4 sv_position : SV_Position;
  float3 normal      : NORMAL0;
  float2 texcoord    : TEXCOORD0;
  float3 world_pos   : TEXCOORD1;
};

  [shader("vertex")]
VSOutput main(uint vertex_index : SV_VertexID)
{
  RN_ModelRoot *pc = (RN_ModelRoot*)g_root.addr;
  uint idx = vertex_index;

  float3 *positions = pc->positions;
  float3 *normals   = pc->normals;
  float2 *texcoords = pc->texcoords;

  float3x3 linear_part = (float3x3)pc->world_from_model;
  float3x3 cofactor    = float3x3(
    cross(linear_part[1], linear_part[2]),
    cross(linear_part[2], linear_part[0]),
    cross(linear_part[0], linear_part[1]));
  float determinant_sign = dot(linear_part[0], cofactor[0]) < 0.0 ? -1.0 : 1.0;

  VSOutput out;
  out.sv_position = mul(pc->clip_from_model, float4(positions[idx], 1.0));
  out.normal      = normalize(mul(cofactor, normals[idx]) * determinant_sign);
  out.texcoord    = texcoords[idx];
  out.world_pos   = mul(pc->world_from_model, float4(positions[idx], 1.0)).xyz;
  return out;
}
