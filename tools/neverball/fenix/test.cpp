// Small, deterministic CPU acceptance: projected geometry, texture, depth, alpha.
#include "gl_names.h"
#include <GL/gl.h>
#include "adapter.h"
#include <cassert>
#include <cstdio>
int main(){
    nb_fenix_reset();glViewport(0,0,64,64);glClearColor(0,0,0,1);
    glEnable(GL_VERTEX_ARRAY);glEnable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    float v[]={-.8f,-.8f,0,.8f,-.8f,0,0,.8f,0};
    glVertexPointer(3,GL_FLOAT,0,v);glColor4f(1,0,0,1);
    glDrawArrays(GL_TRIANGLES,0,3);
    const auto* pixels=nb_fenix_pixels();
    assert(pixels[32*64+32]==0xf800);
    glTranslatef(0,0,.5f);glColor4f(0,0,1,1);
    glDrawArrays(GL_TRIANGLES,0,3);assert(pixels[32*64+32]==0xf800);
    glLoadIdentity();glTranslatef(0,0,-.0f);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);
    glColor4f(0,1,0,.5f);glDrawArrays(GL_TRIANGLES,0,3);
    assert(pixels[32*64+32]!=0xf800&&pixels[32*64+32]!=0x07e0);
    glDisable(GL_BLEND);glEnable(GL_TEXTURE_2D);
    GLuint t;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);
    const unsigned char rgba[]={0,0,255,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    glColor4f(1,1,1,1);glDrawArrays(GL_TRIANGLES,0,3);assert(pixels[32*64+32]==31);
    nb_fenix_present();assert(nb_fenix_frames()==1&&nb_fenix_triangles()==4);
    puts("PASS FENIX CPU: original scan conversion, depth, alpha and textures");
}
