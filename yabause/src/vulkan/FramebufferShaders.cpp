/*
        Copyright 2019 devMiyax(smiyaxdev@gmail.com)

This file is part of YabaSanshiro.

        YabaSanshiro is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

YabaSanshiro is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

        You should have received a copy of the GNU General Public License
along with YabaSanshiro; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/

// Fragment shader pieces for FramebufferRenderer.cpp. The OpenGL ones in
// yglshaderes.c have similar names there but not the same contents: these
// take the line number from getLinePos() and the block has an extra u_dir.

extern "C" {

extern const char Vkprg_vdp2_drawfb_cram_vulkan_f[] =
    "#version 310 es \n"
    "precision highp sampler2D; \n"
    "precision highp float;\n"
    "layout(binding = 0) uniform vdp2regs { \n"
    " mat4 matrix; \n"
    " float u_pri[8]; \n"
    " float u_alpha[8]; \n"
    " vec4 u_coloroffset;\n"
    " float u_cctl; \n"
    " float u_emu_height; \n"
    " float u_vheight; \n"
    " int u_color_ram_offset; \n"
    " float u_viewport_offset; \n"
    " int u_sprite_window; \n"
    " float u_from;\n"
    " float u_to;\n"
    " int u_dir;\n"
    "}; \n"
    "layout(binding = 1) uniform highp sampler2D s_vdp1FrameBuffer;\n"
    "layout(binding = 2) uniform sampler2D s_color; \n"
    "layout(binding = 3) uniform sampler2D s_line; \n"
    "layout(location = 0) in vec2 v_texcoord;\n"
    "layout(location = 0) out vec4 fragColor;\n"
    "int getLinePos( int dir ){\n"
    "  switch(dir){\n"
    "    case 1: // 90\n"
    "      return int((u_vheight - gl_FragCoord.x-u_viewport_offset) * "
    "u_emu_height);\n"
    "      break;\n"
    "    case 2: // 270\n"
    "      return int((gl_FragCoord.x-u_viewport_offset) * u_emu_height);\n"
    "      break;\n"
    "    case 3: // 180\n"
    "      return int((u_vheight - gl_FragCoord.y-u_viewport_offset) * "
    "u_emu_height);\n"
    "      break;\n"
    "    default:\n"
    "      return int((gl_FragCoord.y-u_viewport_offset) * u_emu_height);\n"
    "      break;\n"
    "  }\n"
    "  return 0;\n"
    "}\n"
    "void main()\n"
    "{\n"
    "  vec2 addr = v_texcoord;\n"
    "  highp vec4 fbColor = texture(s_vdp1FrameBuffer,addr);\n"
    "  int additional = int(fbColor.a * 255.0);\n"
    "  if( (additional & 0x80) == 0 ){ discard; } // show? \n"
    "  int prinumber = (additional&0x07);\n"
    "  highp float depth = u_pri[ prinumber ];\n"
    "  if( depth < u_from || depth > u_to ){ discard; } \n"
    "  vec4 txcol=vec4(0.0,0.0,0.0,1.0);\n"
    "  if( (additional & 0x40) != 0 ){  // index color? \n"
    "    if( fbColor.b >= 0.45 ) {discard;} // draw shadow last path \n"
    "    int colindex = ( int(fbColor.g*65280.0) | int(fbColor.r*255.0)); \n"
    "    if( colindex == 0 ){ if( u_sprite_window != 0 || prinumber == 0) { "
    "discard;} } // hard/vdp1/hon/p02_11.htm 0 data is ignoerd \n"
    "    colindex = colindex + u_color_ram_offset; \n"
    "    txcol = texelFetch( s_color,  ivec2( colindex ,0 )  , 0 );\n"
    "    fragColor = txcol;\n"
    "  }else{ // direct color \n"
    "    if(u_sprite_window == 0 ){ \n"
    "       fragColor = fbColor;\n"
    "    }else{\n"
    "       if( fbColor.r == 0.0 && fbColor.g == 0.0 && fbColor.b == 0.0 ){ "
    "discard; }else{ fragColor = fbColor; }  \n"
    "    }"
    "  } \n"
    "  fragColor += u_coloroffset;  \n";

extern const char Vkprg_vdp2_drawfb_cram_no_color_col_f[] =
    " fragColor.a = 1.0; \n";

extern const char Vkprg_vdp2_drawfb_cram_destalpha_col_f[] =
    " fragColor.a = u_alpha[((additional>>3)&0x07)]; \n";

extern const char Vkprg_vdp2_drawfb_cram_less_color_col_f[] =
    " if( depth <= u_cctl ){ fragColor.a = u_alpha[((additional>>3)&0x07)]; "
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_equal_color_col_f[] =
    " if( depth == u_cctl ){ fragColor.a = u_alpha[((additional>>3)&0x07)]; "
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_more_color_col_f[] =
    " if( depth >= u_cctl ){ fragColor.a = u_alpha[((additional>>3)&0x07)]; "
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_msb_color_col_f[] =
    " if( txcol.a != 0.0 ){ fragColor.a = u_alpha[((additional>>3)&0x07)]; "
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_less_color_add_f[] =
    " if( depth <= u_cctl ){ fragColor.a = 1.0; }else{ fragColor.a = 0.0; } "
    "\n ";

extern const char Vkprg_vdp2_drawfb_cram_equal_color_add_f[] =
    " if( depth == u_cctl ){ fragColor.a = 1.0; }else{ fragColor.a = 0.0; } "
    "\n ";

extern const char Vkprg_vdp2_drawfb_cram_more_color_add_f[] =
    " if( depth >= u_cctl ){ fragColor.a = 1.0; }else{ fragColor.a = 0.0; } "
    "\n ";

extern const char Vkprg_vdp2_drawfb_cram_msb_color_add_f[] =
    " if( txcol.a != 0.0 ){ fragColor.a = 1.0; }else{ fragColor.a = 0.0; } \n ";

extern const char Vkprg_vdp2_drawfb_line_blend_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );\n"
    "  fragColor = (fragColor*fragColor.a) + lncol*(1.0-fragColor.a); \n";

extern const char Vkprg_vdp2_drawfb_line_add_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );\n"
    "  fragColor =  fragColor + lncol * fragColor.a ;  \n";

extern const char Vkprg_vdp2_drawfb_cram_less_line_dest_alpha_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );      \n"
    "  if( depth <= u_cctl ){ fragColor = (fragColor*(1.0-lncol.a)) + "
    "lncol*lncol.a; } \n";

extern const char Vkprg_vdp2_drawfb_cram_equal_line_dest_alpha_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );      \n"
    "  if( depth == u_cctl ){ fragColor = (fragColor*(1.0-lncol.a)) + "
    "lncol*lncol.a; } \n";

extern const char Vkprg_vdp2_drawfb_cram_more_line_dest_alpha_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );      \n"
    "  if( depth >= u_cctl ){ fragColor = (fragColor*(1.0-lncol.a)) + "
    "lncol*lncol.a; } \n";

extern const char Vkprg_vdp2_drawfb_cram_msb_line_dest_alpha_f[] =
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 lncol = texelFetch( s_line, linepos,0 );      \n"
    "  if( txcol.a != 0.0 ){ fragColor = (fragColor*(1.0-lncol.a)) + "
    "lncol*lncol.a; }\n";

extern const char Vkprg_vdp2_drawfb_cram_eiploge_vulkan_f[] =
    "  gl_FragDepth = depth;\n"
    "}\n";

extern const char Vkprg_vdp2_drawfb_hblank_vulkan_f[] =
    "#version 310 es \n"
    "precision highp sampler2D; \n"
    "precision highp float;\n"
    "layout(binding = 0) uniform vdp2regs { \n"
    " mat4 matrix; \n"
    " float u_pri[8]; \n"
    " float u_alpha[8]; \n"
    " vec4 u_coloroffset;\n"
    " float u_cctl; \n"
    " float u_emu_height; \n"
    " float u_vheight; \n"
    " int u_color_ram_offset; \n"
    " float u_viewport_offset; \n"
    " int u_sprite_window; \n"
    " float u_from;\n"
    " float u_to;\n"
    " int u_dir;\n"
    "}; \n"
    "layout(binding = 1) uniform highp sampler2D s_vdp1FrameBuffer;\n"
    "layout(binding = 2) uniform sampler2D s_color; \n"
    "layout(binding = 3) uniform sampler2D s_line; \n"
    "layout(location = 0) in vec2 v_texcoord;\n"
    "layout(location = 0) out vec4 fragColor;\n"
    "int getLinePos( int dir ){\n"
    "  switch(dir){\n"
    "    case 1: // 90\n"
    "      return int((u_vheight - gl_FragCoord.x-u_viewport_offset) * "
    "u_emu_height);\n"
    "      break;\n"
    "    case 2: // 270\n"
    "      return int((gl_FragCoord.x-u_viewport_offset) * u_emu_height);\n"
    "      break;\n"
    "    case 3: // 180\n"
    "      return int((u_vheight - gl_FragCoord.y-u_viewport_offset) * "
    "u_emu_height);\n"
    "      break;\n"
    "    default:\n"
    "      return int((gl_FragCoord.y-u_viewport_offset) * u_emu_height);\n"
    "      break;\n"
    "  }\n"
    "  return 0;\n"
    "}\n"
    "void main()\n"
    "{\n"
    "  ivec2 linepos; \n "
    "  linepos.y = 0; \n "
    "  linepos.x = getLinePos(u_dir);\n"
    "  vec4 linetex = texelFetch( s_line, linepos,0 ); "
    "  vec2 addr = v_texcoord;\n"
    "  highp vec4 fbColor = texture(s_vdp1FrameBuffer,addr);\n"
    "  int additional = int(fbColor.a * 255.0);\n"
    "  if( (additional & 0x80) == 0 ){ discard; } // show? \n"
    "  highp vec4 linepri = texelFetch( s_line, "
    "ivec2(linepos.x,1+(additional&0x07)) ,0 ); \n"
    "  if( linepri.a == 0.0 ) discard; \n"
    "  highp float depth = ((linepri.a*255.0)/10.0)+0.05 ;\n"
    "  if( depth < u_from || depth > u_to ){ discard; } \n"
    "  vec4 txcol=vec4(0.0,0.0,0.0,1.0);\n"
    "  if( (additional & 0x40) != 0 ){  // index color? \n"
    "    if( fbColor.b >= 0.45 ) {discard;} // draw shadow last path \n"
    "    int colindex = ( int(fbColor.g*65280.0) | int(fbColor.r*255.0)); \n"
    "    if( colindex == 0 ){ if( u_sprite_window != 0 || (additional&0x07) == "
    "0 ) { discard;} } // hard/vdp1/hon/p02_11.htm 0 data is ignoerd \n"
    "    colindex = colindex + u_color_ram_offset; \n"
    "    txcol = texelFetch( s_color,  ivec2( colindex ,0 )  , 0 );\n"
    "    fragColor = txcol;\n"
    "  }else{ // direct color \n"
    "    if(u_sprite_window == 0 ){ \n"
    "       fragColor = fbColor;\n"
    "    }else{\n"
    "       if( fbColor.r == 0.0 && fbColor.g == 0.0 && fbColor.b == 0.0 ){ "
    "discard; }else{ fragColor = fbColor; }  \n"
    "    }"
    "  } \n"
    "  fragColor.r = clamp( fragColor.r+(linetex.r-0.5)*2.0,0.0,1.0);      \n"
    "  fragColor.g = clamp( fragColor.g+(linetex.g-0.5)*2.0,0.0,1.0);      \n"
    "  fragColor.b = clamp( fragColor.b+(linetex.b-0.5)*2.0,0.0,1.0);      \n";

extern const char Vkprg_vdp2_drawfb_cram_less_color_col_hblank_f[] =
    " if( depth <= u_cctl ){ \n"
    "  vec4 linealpha = texelFetch( s_line,  "
    "ivec2(linepos.x,(1+8+((additional>>3)&0x07))) , 0 ); "
    "  fragColor.a = linealpha.a; \n"
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_equal_color_col_hblank_f[] =
    " if( depth == u_cctl ){ \n"
    "  vec4 linealpha = texelFetch( s_line, "
    "ivec2(linepos.x,(1+8+((additional>>3)&0x07))) , 0 ); \n"
    "  fragColor.a = linealpha.a; \n"
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_more_color_col_hblank_f[] =
    " if( depth >= u_cctl ){ \n"
    "  vec4 linealpha = texelFetch( s_line,  "
    "ivec2(linepos.x,(1+8+((additional>>3)&0x07))) , 0 ); "
    "  fragColor.a = linealpha.a; \n"
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_msb_color_col_hblank_f[] =
    " if( txcol.a != 0.0 ){ \n"
    "  vec4 linealpha = texelFetch( s_line,  "
    "ivec2(linepos.x,(1+8+((additional>>3)&0x07))) , 0 ); "
    "  fragColor.a = linealpha.a; \n"
    "}else{ fragColor.a = 1.0; } \n ";

extern const char Vkprg_vdp2_drawfb_cram_destalpha_col_hblank_f[] =
    "  vec4 linealpha = texelFetch( s_line,  "
    "ivec2(linepos.x,(1+8+((additional>>3)&0x07))) , 0 ); "
    "  fragColor.a = linealpha.a; \n";

} // extern "C"
