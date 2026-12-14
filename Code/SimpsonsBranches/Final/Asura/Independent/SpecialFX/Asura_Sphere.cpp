// Unit sphere for the special effects: 38 vertices, 72 faces, built once from one octant.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Sphere.h"
#include "Asura_Vector_3.h"
#include "MSL_math.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// One triangle: three indices into the vertex table.
class TRI_FACE {
public:
    int v[3];
};

// One sphere vertex: position, colour and texture coordinates.
class Asura_Sphere_Vertex {
public:
    float x, y, z;
    unsigned int Colour;
    float U, V;
};

Asura_Vector_3 OctantVertex[10];
TRI_FACE SphereFace[72];
Asura_Sphere_Vertex SphereVertex[38];
unsigned short SphereIndices[216];

// One octant: the pole, then rows of 2, 3 and 4 vertices 30 degrees apart down to the equator.
static void Generate_SphereOctant()
{
    float i, j;

    Asura_Vector_3 *o = OctantVertex;

    o->x = 0.0f; o->y = 0.0f; o->z = 1.0f; o++;

    for (i = 1.0f; i < 3.0f; i += 1.0f)
    {
        float cosPhi, sinPhi;
        {
            float phi = 0.5235988f * i;
            cosPhi = (float)cos(phi);
            sinPhi = (float)sin(phi);
        }

        o->x = sinPhi; o->y = 0.0f; o->z = cosPhi; o++;

        for (j = 1.0f; j < i; j += 1.0f)
        {
            float cosTheta, sinTheta;
            {
                float theta = (1.5707964f * j) / i;
                cosTheta = (float)cos(theta);
                sinTheta = (float)sin(theta);
            }
            o->x = cosTheta * sinPhi; o->y = sinTheta * sinPhi; o->z = cosPhi; o++;
        }

        o->x = 0.0f; o->y = sinPhi; o->z = cosPhi; o++;
    }

    o->x = 1.0f; o->y = 0.0f; o->z = 0.0f; o++;

    for (j = 1.0f; j < 3.0f; j += 1.0f)
    {
        float cosTheta, sinTheta;
        {
            float theta = 0.5235988f * j;
            cosTheta = (float)cos(theta);
            sinTheta = (float)sin(theta);
        }
        o->x = cosTheta; o->y = sinTheta; o->z = 0.0f; o++;
    }

    o->x = 0.0f; o->y = 1.0f; o->z = 0.0f;
}

// Copies a position into a vertex.
static inline void CopyVertex(Asura_Sphere_Vertex *pxVertex, const Asura_Vector_3 *pxPosition)
{
    pxVertex->x = pxPosition->x; pxVertex->y = pxPosition->y; pxVertex->z = pxPosition->z;
}

// Builds the sphere tables. Octant mirrored into the four quadrants of both hemispheres; faces fan from each ring to
// the next; face indices; UVs from each vertex's latitude and longitude.
void Generate_Sphere()
{
    {
        int i, j;
        Asura_Sphere_Vertex *v = SphereVertex;
        Asura_Vector_3 *o = OctantVertex;

        Generate_SphereOctant();

        CopyVertex(v++, o);

        i = 0;
        while (++i <= 3)
        {
            o += i;

            j = i;
            while (--j >= 0)
            {
                v->x = o->x; v->y = o->y; v->z = o->z;
                o++; v++;
            }
            j = i;
            while (--j >= 0)
            {
                v->x = -o->x;
                v->y = o->y;
                v->z = o->z;
                o--; v++;
            }
            j = i;
            while (--j >= 0)
            {
                v->x = -o->x;
                v->y = -o->y;
                v->z = o->z;
                o++; v++;
            }
            j = i;
            while (--j >= 0)
            {
                v->x = o->x;
                v->y = -o->y;
                v->z = o->z;
                o--; v++;
            }
        }

        while (--i > 1)
        {
            o -= i;

            j = i;
            while (--j > 0)
            {
                v->x = o->x;
                v->y = o->y;
                v->z = -o->z;
                o++; v++;
            }
            j = i;
            while (--j > 0)
            {
                v->x = -o->x;
                v->y = o->y;
                v->z = -o->z;
                o--; v++;
            }
            j = i;
            while (--j > 0)
            {
                v->x = -o->x;
                v->y = -o->y;
                v->z = -o->z;
                o++; v++;
            }
            j = i;
            while (--j > 0)
            {
                v->x = o->x;
                v->y = -o->y;
                v->z = -o->z;
                o--; v++;
            }
        }

        v->x = -o[-1].x;
        v->y = -o[-1].y;
        v->z = -o[-1].z;
    }

    {
        TRI_FACE *f = SphereFace;
        int kv, kw, ko, kv0, kw0, i, j;

        kv = 0; kw = 1;

        for (i = 0; i < 3; i++)
        {
            kv0 = kv; kw0 = kw;
            for (ko = 0; ko < 3; ko++)
            {
                for (j = i; ; j--)
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kw; f++;
                    if (j == 0)
                        break;
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kv; f++;
                }
            }
            for (j = i; ; j--)
            {
                if (j == 0)
                {
                    f->v[0] = kv0; f->v[1] = kw; f->v[2] = kw0; f++;
                    kv++;
                    kw++;
                    break;
                }
                f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kw; f++;
                if (j == 1)
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = kv0; f++;
                }
                else
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kv; f++;
                }
            }
        }

        while (--i >= 0)
        {
            kv0 = kv; kw0 = kw;
            for (ko = 0; ko < 3; ko++)
            {
                for (j = i; ; j--)
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kv; f++;
                    if (j == 0)
                        break;
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kw; f++;
                }
            }
            for (j = i; ; j--)
            {
                if (j == 0)
                {
                    f->v[0] = kv; f->v[1] = kw0; f->v[2] = kv0; f++;
                    kv++;
                    kw++;
                    break;
                }
                f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kv; f++;
                if (j == 1)
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = kw0; f++;
                }
                else
                {
                    f->v[0] = kv; f->v[1] = kw; f->v[2] = ++kw; f++;
                }
            }
        }
    }

    {
        int i;
        Asura_Sphere_Vertex *vSphere = SphereVertex;
        for (i = 0; i < 38; i++)
        {
            SphereVertex[i].U = 16.0f * (0.5f + (float)acos(vSphere->y) / 6.2831855f);
            SphereVertex[i].V = 16.0f * (0.5f + atan2f(vSphere->z, vSphere->x) / 6.2831855f);
            SphereVertex[i].Colour = 0x3fffffff;
            vSphere++;
        }

        for (i = 0; i < sizeof(SphereFace) / sizeof(SphereFace[0]); i++)
        {
            SphereIndices[i * 3 + 0] = SphereFace[i].v[0];
            SphereIndices[i * 3 + 1] = SphereFace[i].v[1];
            SphereIndices[i * 3 + 2] = SphereFace[i].v[2];
        }
    }
}
