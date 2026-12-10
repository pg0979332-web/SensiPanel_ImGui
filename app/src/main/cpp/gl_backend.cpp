#include "gl_backend.h"

#include <GLES3/gl3.h>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace
{
    GLuint g_prog = 0, g_vao = 0, g_vbo = 0, g_ibo = 0, g_tex = 0;
    GLint  g_loc_tex = -1, g_loc_proj = -1;

    const char* kVS =
        "#version 300 es\n"
        "precision highp float;\n"
        "layout(location=0) in vec2 Position;\n"
        "layout(location=1) in vec2 UV;\n"
        "layout(location=2) in vec4 Color;\n"
        "uniform mat4 ProjMtx;\n"
        "out vec2 Frag_UV;\n"
        "out vec4 Frag_Color;\n"
        "void main(){ Frag_UV=UV; Frag_Color=Color; gl_Position=ProjMtx*vec4(Position.xy,0.0,1.0); }\n";

    const char* kFS =
        "#version 300 es\n"
        "precision mediump float;\n"
        "uniform sampler2D Texture;\n"
        "in vec2 Frag_UV;\n"
        "in vec4 Frag_Color;\n"
        "layout(location=0) out vec4 Out_Color;\n"
        "void main(){ Out_Color = Frag_Color * texture(Texture, Frag_UV.st); }\n";

    GLuint compile(GLenum type, const char* src)
    {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            char log[512] = {};
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            fprintf(stderr, "shader error: %s\n", log);
        }
        return s;
    }
}

namespace glb
{
    bool init()
    {
        GLuint vs = compile(GL_VERTEX_SHADER, kVS);
        GLuint fs = compile(GL_FRAGMENT_SHADER, kFS);
        g_prog = glCreateProgram();
        glAttachShader(g_prog, vs);
        glAttachShader(g_prog, fs);
        glLinkProgram(g_prog);
        glDeleteShader(vs);
        glDeleteShader(fs);
        GLint ok = 0;
        glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
        if (!ok) return false;
        g_loc_tex = glGetUniformLocation(g_prog, "Texture");
        g_loc_proj = glGetUniformLocation(g_prog, "ProjMtx");

        glGenVertexArrays(1, &g_vao);
        glGenBuffers(1, &g_vbo);
        glGenBuffers(1, &g_ibo);
        glBindVertexArray(g_vao);
        glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_ibo);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, pos));
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, uv));
        glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(ImDrawVert), (void*)offsetof(ImDrawVert, col));
        glBindVertexArray(0);

        // font atlas -> texture
        ImGuiIO& io = ImGui::GetIO();
        unsigned char* pixels = nullptr;
        int w = 0, h = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
        glGenTextures(1, &g_tex);
        glBindTexture(GL_TEXTURE_2D, g_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        io.Fonts->SetTexID((ImTextureID)(intptr_t)g_tex);
        return true;
    }

    void shutdown()
    {
        // The EGL context is usually already gone; deleting is harmless either way.
        if (g_tex) glDeleteTextures(1, &g_tex);
        if (g_vbo) glDeleteBuffers(1, &g_vbo);
        if (g_ibo) glDeleteBuffers(1, &g_ibo);
        if (g_vao) glDeleteVertexArrays(1, &g_vao);
        if (g_prog) glDeleteProgram(g_prog);
        g_tex = g_vbo = g_ibo = g_vao = g_prog = 0;
    }

    void render(ImDrawData* dd)
    {
        const int fb_w = (int)(dd->DisplaySize.x * dd->FramebufferScale.x);
        const int fb_h = (int)(dd->DisplaySize.y * dd->FramebufferScale.y);
        glViewport(0, 0, fb_w, fb_h);
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (fb_w <= 0 || fb_h <= 0 || !g_prog) return;

        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glEnable(GL_SCISSOR_TEST);

        const float L = dd->DisplayPos.x, R = dd->DisplayPos.x + dd->DisplaySize.x;
        const float T = dd->DisplayPos.y, B = dd->DisplayPos.y + dd->DisplaySize.y;
        const float proj[4][4] = {
            { 2.0f / (R - L),   0.0f,            0.0f, 0.0f },
            { 0.0f,             2.0f / (T - B),  0.0f, 0.0f },
            { 0.0f,             0.0f,           -1.0f, 0.0f },
            { (R + L) / (L - R), (T + B) / (B - T), 0.0f, 1.0f },
        };

        glUseProgram(g_prog);
        glUniform1i(g_loc_tex, 0);
        glUniformMatrix4fv(g_loc_proj, 1, GL_FALSE, &proj[0][0]);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(g_vao);

        const ImVec2 clip_off = dd->DisplayPos;
        const ImVec2 clip_scale = dd->FramebufferScale;

        for (int n = 0; n < dd->CmdListsCount; n++)
        {
            const ImDrawList* cl = dd->CmdLists[n];
            glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)cl->VtxBuffer.Size * sizeof(ImDrawVert), cl->VtxBuffer.Data, GL_STREAM_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)cl->IdxBuffer.Size * sizeof(ImDrawIdx), cl->IdxBuffer.Data, GL_STREAM_DRAW);

            for (int i = 0; i < cl->CmdBuffer.Size; i++)
            {
                const ImDrawCmd* pcmd = &cl->CmdBuffer[i];
                if (pcmd->UserCallback)
                {
                    if (pcmd->UserCallback != ImDrawCallback_ResetRenderState)
                        pcmd->UserCallback(cl, pcmd);
                    continue;
                }
                ImVec2 cmin((pcmd->ClipRect.x - clip_off.x) * clip_scale.x, (pcmd->ClipRect.y - clip_off.y) * clip_scale.y);
                ImVec2 cmax((pcmd->ClipRect.z - clip_off.x) * clip_scale.x, (pcmd->ClipRect.w - clip_off.y) * clip_scale.y);
                if (cmax.x <= cmin.x || cmax.y <= cmin.y) continue;
                glScissor((int)cmin.x, (int)((float)fb_h - cmax.y), (int)(cmax.x - cmin.x), (int)(cmax.y - cmin.y));
                glBindTexture(GL_TEXTURE_2D, (GLuint)(intptr_t)pcmd->GetTexID());
                glDrawElements(GL_TRIANGLES, (GLsizei)pcmd->ElemCount,
                               sizeof(ImDrawIdx) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT,
                               (void*)(intptr_t)(pcmd->IdxOffset * sizeof(ImDrawIdx)));
            }
        }
        glBindVertexArray(0);
        glDisable(GL_SCISSOR_TEST);
    }
}
