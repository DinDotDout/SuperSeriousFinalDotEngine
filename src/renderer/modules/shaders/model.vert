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

    VSOutput out;
    out.sv_position = mul(pc->clip_from_model, float4(positions[idx], 1.0));
    out.normal      = mul(pc->world_from_model, float4(normals[idx], 0.0)).xyz;
    out.texcoord    = texcoords[idx];
    out.world_pos   = mul(pc->world_from_model, float4(positions[idx], 1.0)).xyz;
    return out;
}
