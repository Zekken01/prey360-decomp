// XENON: the Xbox 360 renderer is Direct3D; there is no OpenGL. These are the
// OpenGL types and enums the shared renderer headers still name.
#ifndef __QGL_XENON_H__
#define __QGL_XENON_H__

typedef unsigned int	GLenum;
typedef unsigned char	GLboolean;
typedef unsigned int	GLbitfield;
typedef signed char		GLbyte;
typedef short			GLshort;
typedef int				GLint;
typedef int				GLsizei;
typedef unsigned char	GLubyte;
typedef unsigned short	GLushort;
typedef unsigned int	GLuint;
typedef float			GLfloat;
typedef float			GLclampf;
typedef double			GLdouble;
typedef double			GLclampd;
typedef void			GLvoid;


// OpenGL 1.1 enum values the shared renderer code names (values from the OpenGL specification).
// Venom's D3D back end does not use them; they let id's files compile.
#define GL_ADD                           0x0104
#define GL_ALL_ATTRIB_BITS               0x000fffff
#define GL_ALPHA                         0x1906
#define GL_ALPHA8                        0x803C
#define GL_ALPHA_SCALE                   0x0D1C
#define GL_ALPHA_TEST                    0x0BC0
#define GL_ALWAYS                        0x0207
#define GL_BACK                          0x0405
#define GL_BLEND                         0x0BE2
#define GL_BLUE                          0x1905
#define GL_CLAMP                         0x2900
#define GL_COLOR_ARRAY                   0x8076
#define GL_COLOR_BUFFER_BIT              0x00004000
#define GL_COLOR_INDEX                   0x1900
#define GL_COMPILE                       0x1300
#define GL_CULL_FACE                     0x0B44
#define GL_DECAL                         0x2101
#define GL_DECR                          0x1E03
#define GL_DEPTH_BUFFER_BIT              0x00000100
#define GL_DEPTH_COMPONENT               0x1902
#define GL_DEPTH_TEST                    0x0B71
#define GL_DST_ALPHA                     0x0304
#define GL_DST_COLOR                     0x0306
#define GL_EQUAL                         0x0202
#define GL_EXTENSIONS                    0x1F03
#define GL_EYE_PLANE                     0x2502
#define GL_FALSE                         0
#define GL_FILL                          0x1B02
#define GL_FLOAT                         0x1406
#define GL_FOG                           0x0B60
#define GL_FRONT                         0x0404
#define GL_FRONT_AND_BACK                0x0408
#define GL_GEQUAL                        0x0206
#define GL_GREATER                       0x0204
#define GL_INCR                          0x1E02
#define GL_INTENSITY8                    0x804B
#define GL_INVALID_ENUM                  0x0500
#define GL_INVALID_OPERATION             0x0502
#define GL_INVALID_VALUE                 0x0501
#define GL_KEEP                          0x1E00
#define GL_LEQUAL                        0x0203
#define GL_LESS                          0x0201
#define GL_LIGHTING                      0x0B50
#define GL_LINE                          0x1B01
#define GL_LINEAR                        0x2601
#define GL_LINEAR_MIPMAP_LINEAR          0x2703
#define GL_LINEAR_MIPMAP_NEAREST         0x2701
#define GL_LINES                         0x0001
#define GL_LINE_LOOP                     0x0002
#define GL_LINE_STIPPLE                  0x0B24
#define GL_LUMINANCE                     0x1909
#define GL_LUMINANCE8                    0x8040
#define GL_LUMINANCE8_ALPHA8             0x8045
#define GL_LUMINANCE_ALPHA               0x190A
#define GL_MAX_TEXTURE_SIZE              0x0D33
#define GL_MODELVIEW                     0x1700
#define GL_MODELVIEW_MATRIX              0x0BA6
#define GL_MODELVIEW_STACK_DEPTH         0x0BA3
#define GL_MODULATE                      0x2100
#define GL_NEAREST                       0x2600
#define GL_NEAREST_MIPMAP_LINEAR         0x2702
#define GL_NEAREST_MIPMAP_NEAREST        0x2700
#define GL_NONE                          0
#define GL_NORMAL_ARRAY                  0x8075
#define GL_NO_ERROR                      0
#define GL_OBJECT_LINEAR                 0x2401
#define GL_OBJECT_PLANE                  0x2501
#define GL_ONE                           1
#define GL_ONE_MINUS_DST_ALPHA           0x0305
#define GL_ONE_MINUS_DST_COLOR           0x0307
#define GL_ONE_MINUS_SRC_ALPHA           0x0303
#define GL_ONE_MINUS_SRC_COLOR           0x0301
#define GL_OUT_OF_MEMORY                 0x0505
#define GL_PACK_ALIGNMENT                0x0D05
#define GL_POLYGON                       0x0009
#define GL_POLYGON_OFFSET_FILL           0x8037
#define GL_POLYGON_OFFSET_LINE           0x2A02
#define GL_PROJECTION                    0x1701
#define GL_Q                             0x2003
#define GL_QUADS                         0x0007
#define GL_R                             0x2002
#define GL_RENDERER                      0x1F01
#define GL_REPEAT                        0x2901
#define GL_REPLACE                       0x1E01
#define GL_RGB                           0x1907
#define GL_RGB5                          0x8050
#define GL_RGB8                          0x8051
#define GL_RGBA                          0x1908
#define GL_RGBA4                         0x8056
#define GL_RGBA2                         0x8055
#define GL_RGBA8                         0x8058
#define GL_S                             0x2000
#define GL_SCISSOR_TEST                  0x0C11
#define GL_SMOOTH                        0x1D01
#define GL_SRC_ALPHA                     0x0302
#define GL_SRC_ALPHA_SATURATE            0x0308
#define GL_SRC_COLOR                     0x0300
#define GL_STACK_OVERFLOW                0x0503
#define GL_STACK_UNDERFLOW               0x0504
#define GL_STENCIL_BUFFER_BIT            0x00000400
#define GL_STENCIL_INDEX                 0x1901
#define GL_STENCIL_TEST                  0x0B90
#define GL_T                             0x2001
#define GL_TEXTURE                       0x1702
#define GL_TEXTURE_2D                    0x0DE1
#define GL_TEXTURE_BORDER_COLOR          0x1004
#define GL_TEXTURE_COORD_ARRAY           0x8078
#define GL_TEXTURE_ENV                   0x2300
#define GL_TEXTURE_ENV_COLOR             0x2201
#define GL_TEXTURE_ENV_MODE              0x2200
#define GL_TEXTURE_GEN_MODE              0x2500
#define GL_TEXTURE_GEN_Q                 0x0C63
#define GL_TEXTURE_GEN_R                 0x0C62
#define GL_TEXTURE_GEN_S                 0x0C60
#define GL_TEXTURE_GEN_T                 0x0C61
#define GL_TEXTURE_MAG_FILTER            0x2800
#define GL_TEXTURE_MIN_FILTER            0x2801
#define GL_TEXTURE_WRAP_S                0x2802
#define GL_TEXTURE_WRAP_T                0x2803
#define GL_TRIANGLES                     0x0004
#define GL_TRIANGLE_FAN                  0x0006
#define GL_TRUE                          1
#define GL_UNSIGNED_BYTE                 0x1401
#define GL_UNSIGNED_INT                  0x1405
#define GL_UNSIGNED_SHORT                0x1403
#define GL_VENDOR                        0x1F00
#define GL_VERSION                       0x1F02
#define GL_VERTEX_ARRAY                  0x8074
#define GL_ZERO                          0

#endif
