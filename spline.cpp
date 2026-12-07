#include "raylib.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>
struct Vec {
    double x, y;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator*(double a) const { return {x*a,y*a}; }
};
double length(Vec p) { return std::hypot(p.x,p.y); }
struct Section { Vec center, left, right; double distance; };
constexpr int steps = 64, widthPx = 1280, heightPx = 800, supersample = 2;
void require(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }

std::vector<Vec> readPoints(const char* path) {
    std::ifstream file{std::filesystem::path(path)};
    require(file.is_open(),"Cannot open point file.");
    std::vector<Vec> points;
    std::string line;
    for (int row=1; std::getline(file,line); ++row) {
        std::istringstream in(line);
        in >> std::ws;
        if (in.eof()) continue;
        Vec p; char comma, extra;
        if (!(in >> p.x >> comma >> p.y) || comma != ',' || (in >> extra)
            || !std::isfinite(p.x) || !std::isfinite(p.y))
            throw std::runtime_error("Expected x,y on line "+std::to_string(row));
        if (points.empty() || length(p-points.back())>0) points.push_back(p);
    }
    require(points.size()>=2,"Supply at least two distinct consecutive points.");
    return points;
}

std::vector<Section> extrude(const std::vector<Vec>& p,double width) {
    std::vector<Section> mesh;
    for (size_t i=0;i+1<p.size();++i) {
        Vec a=p[i], b=p[i+1];
        Vec prev=i?p[i-1]:a+(a-b);
        Vec next=i+2<p.size()?p[i+2]:b+(b-a);
        // Hermite representation of a uniform Catmull-Rom segment.
        Vec m0=(b-prev)*0.5, m1=(next-a)*0.5;
        Vec c=(b-a)*3-m0*2-m1, d=(a-b)*2+m0+m1;
        for (int j=i?1:0;j<=steps;++j) {
            double t=double(j)/steps;
            Vec center=a+(m0+(c+d*t)*t)*t;
            Vec tangent=m0+(c*2+d*(3*t))*t;
            if (length(tangent)==0) tangent=b-a;
            Vec normal=Vec{-tangent.y,tangent.x}*(width/(2*length(tangent)));
            double s=mesh.empty()?0:mesh.back().distance+length(center-mesh.back().center);
            mesh.push_back({center,center+normal,center-normal,s});
        }
    }
    return mesh;
}

struct View {
    Vec center;
    double scale;
    float x;
    Vector2 project(Vec p) const {
        return {float(x+(p.x-center.x)*scale),float(434-(p.y-center.y)*scale)};
    }
};

void panel(float x) {
    const Color grid{37,54,63,255};
    DrawRectangle(int(x)-294,147,588,577,{25,39,48,255});
    for (int i=-8;i<=8;++i) {
        DrawLine(int(x)+32*i,148,int(x)+32*i,723,grid);
        DrawLine(int(x)-294,436+32*i,int(x)+294,436+32*i,grid);
    }
}

void drawWire(const std::vector<Section>& mesh,const std::vector<Vec>& points,View view) {
    const Color wire{100,171,183,255}, gold{255,203,122,255};
    auto line=[&](Vec a,Vec b,Color color) {
        DrawLineEx(view.project(a),view.project(b),1.1f,color);
    };
    for (size_t i=1;i<mesh.size();++i) {
        const auto& a=mesh[i-1]; const auto& b=mesh[i];
        line(a.left,b.left,wire); line(a.right,b.right,wire); line(a.center,b.center,gold);
        if (i%4==0) {
            line(b.left,b.right,wire);
            line(mesh[i-4].right,b.left,wire);
        }
    }
    line(mesh.front().left,mesh.front().right,wire);
    for (Vec p:points) DrawCircleV(view.project(p),3.8f,gold);
}

void drawRibbon(const std::vector<Section>& mesh,View view,Texture2D texture,double width) {
    const double repeatLength=width*texture.width/texture.height;
    auto vertex=[&](Vec p,double distance,float across) {
        Vector2 screen=view.project(p);
        rlTexCoord2f(float(distance/repeatLength),across);
        rlVertex2f(screen.x,screen.y);
    };
    // raylib's rlgl batch converts each quad to two textured triangles.
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (size_t i=1;i<mesh.size();++i) {
        const auto& a=mesh[i-1]; const auto& b=mesh[i];
        vertex(a.left,a.distance,0); vertex(a.right,a.distance,1);
        vertex(b.right,b.distance,1); vertex(b.left,b.distance,0);
    }
    rlEnd();
    rlSetTexture(0);
}

int main(int argc,char** argv) {
    if (argc!=4) { std::cerr<<"Usage: spline points.txt texture.png width\n"; return 2; }
    try {
        char* end=nullptr;
        double width=std::strtod(argv[3],&end);
        require(*end==0 && width>0 && std::isfinite(width),"Width must be positive and finite.");
        auto points=readPoints(argv[1]); auto mesh=extrude(points,width);
        Vec lo=mesh.front().left,hi=lo;
        for (const auto& s:mesh) for (Vec v:{s.left,s.right}) {
            require(std::isfinite(v.x)&&std::isfinite(v.y),"Coordinates exceed numeric range.");
            lo={std::min(lo.x,v.x),std::min(lo.y,v.y)};
            hi={std::max(hi.x,v.x),std::max(hi.y,v.y)};
        }
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(320,200,"Spline assignment");
        require(IsWindowReady(),"Cannot initialize raylib.");
        Texture2D texture=LoadTexture(argv[2]);
        require(IsTextureValid(texture),"Cannot load texture. Supply a PNG or JPEG.");
        SetTextureWrap(texture,TEXTURE_WRAP_REPEAT);
        SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
        RenderTexture2D target=LoadRenderTexture(widthPx*supersample,heightPx*supersample);
        require(IsRenderTextureValid(target),"Cannot create render target.");
        View view{(lo+hi)*0.5,std::min(526/(hi.x-lo.x),516/(hi.y-lo.y)),330};
        std::ostringstream stats;
        stats<<points.size()<<" control points    /    Width "<<width<<" units    /    "
             <<2*(mesh.size()-1)<<" triangles";
        const Color light{233,241,241,255},muted{165,190,194,255};
        BeginTextureMode(target);
        ClearBackground({14,24,31,255});
        Camera2D camera{}; camera.zoom=supersample;
        BeginMode2D(camera);
        DrawText("Catmull-Rom ribbon",34,26,40,light);
        DrawText(stats.str().c_str(),36,79,16,muted);
        DrawText("Spline and mesh",36,116,22,light);
        DrawText("Textured extrusion",656,116,22,light);
        panel(view.x);
        drawWire(mesh,points,view);
        view.x=950;
        panel(view.x);
        drawRibbon(mesh,view,texture,width);
        DrawText("Gold points mark the interpolation knots",36,748,16,muted);
        DrawText("Texture repeats along the arc length",656,748,16,muted);
        EndMode2D();
        EndTextureMode();

        Image frame=LoadImageFromTexture(target.texture);
        require(IsImageValid(frame),"Cannot read raylib framebuffer.");
        ImageFlipVertical(&frame);
        ImageResize(&frame,widthPx,heightPx);
        bool saved=ExportImage(frame,"output.png");
        UnloadImage(frame); UnloadRenderTexture(target); UnloadTexture(texture);
        CloseWindow();
        require(saved,"Cannot save output.png.");
        std::cout<<"Saved output.png\n";
        return 0;
    } catch (const std::exception& e) {
        if (IsWindowReady()) CloseWindow();
        std::cerr<<e.what()<<"\n"; return 1;
    }
}
