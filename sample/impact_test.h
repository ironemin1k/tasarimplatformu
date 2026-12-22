// Impact fixture for the off-screen Vulkan sample. The host supplies test
// impulses to the front door on the camera side. Short free flight only,
// ending before ground contact. This is not a collision solver.
#pragma once
#include "../core/vk_damage.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

struct ImpactTest {
    // Rows of the rigid world transform, streamed once per instance.
    struct Pose { float m[12] = {1,0,0,0, 0,1,0,0, 0,0,1,0}; };
    struct Flight {
        float x,y,z, vx,vy,vz, pitch,yaw;
        Pose at(float t) const {
            const float a = pitch*t, b = yaw*t;
            const float s = std::sin(a), c = std::cos(a), u = std::sin(b), v = std::cos(b);
            Pose p{{v,u*s,u*c,0, 0,c,-s,0, -u,v*s,v*c,0}};
            // Rotate about the piece's centre of mass, then translate it.
            const float center[] = {x+vx*t, y+vy*t-4.905f*t*t, z+vz*t};
            for (int r=0; r<3; ++r) {
                float* row = p.m + 4*r;
                row[3] = center[r] - (x*row[0] + y*row[1] + z*row[2]);
            }
            return p;
        }
    };
    static constexpr unsigned shell=0, panel=1, intactPane=2, firstShard=3;
    static constexpr int cycle=60, hit=20;
    static constexpr float dt=1.f/120.f;
    int door=-1, releases=0;
    size_t pane=0;
    std::vector<vg::DamagePiece> pieces;
    std::unique_ptr<vg::DamageState> joints;
    std::unique_ptr<vg::GlassState> glass;
    std::vector<unsigned> drawPose;
    std::vector<Pose> poses;
    std::vector<Flight> flight;

    bool prepare(vg::VehicleMesh& mesh, vg::Part& all) {
        pieces = vg::buildDamage(mesh);
        // Find the front-most real side window and its carrier, not a
        // particular model's part order or a decorative glass material.
        auto panes = vg::prepareGlass(mesh);
        float front=-1.e6f;
        for (size_t i=0; i<panes->size(); ++i) {
            const auto& window=(*panes)[i].pane;
            if (window.center[0]>=0 || window.center[2]<=front || (*panes)[i].shards.empty()) continue;
            for (size_t j=1; j<pieces.size(); ++j) {
                const auto& d=pieces[j];
                if (d.name.rfind("Door_",0)==0 && !d.attach.empty() &&
                    std::find(d.parts.begin(),d.parts.end(),window.part)!=d.parts.end()) {
                    door=int(j); pane=i; front=window.center[2];
                }
            }
        }
        if (door<0) return false;
        joints=std::make_unique<vg::DamageState>(pieces);
        glass=std::make_unique<vg::GlassState>(panes);
        const auto& d=pieces[door];
        const auto& window=(*panes)[pane];
        // Preserve the material of every triangle including the printed edge.
        // Partition before flattening, so each triangle is drawn exactly once.
        auto& src=mesh.parts[window.pane.part];
        std::vector<bool> isGlass(src.indices.size());
        for (auto idx:window.pane.tris) isGlass[idx]=true;
        vg::Part intact;
        intact.verts=src.verts;
        for (auto& sm:src.submeshes) {
            const uint32_t begin=uint32_t(intact.indices.size()), end=sm.firstIndex+sm.indexCount;
            uint32_t write=sm.firstIndex;
            for (uint32_t i=sm.firstIndex; i<end; i+=3) {
                if (isGlass[i]) intact.indices.insert(intact.indices.end(),src.indices.begin()+i,src.indices.begin()+i+3);
                else for (unsigned k=0; k<3; ++k) src.indices[write++]=src.indices[i+k];
            }
            sm.indexCount=write-sm.firstIndex;
            if (intact.indices.size()>begin) intact.submeshes.push_back({sm.material,begin,uint32_t(intact.indices.size())-begin});
        }
        if (intact.indices.size()!=3*window.pane.tris.size()) return false;
        std::vector<vg::Part> carried;
        for (size_t i=1; i<pieces.size(); ++i) {
            int parent=int(i);
            while (parent>0 && parent!=door) parent=pieces[parent].parent;
            if (parent!=door) continue;
            for (int id:pieces[i].parts) {
                carried.push_back(std::move(mesh.parts[id]));
                mesh.parts[id]=vg::Part{};
            }
        }
        all=vg::flatten(mesh,true);
        drawPose.assign(all.submeshes.size(),shell);
        auto append=[&](const vg::Part& p,unsigned pose) {
            uint32_t base=uint32_t(all.verts.size());
            all.verts.insert(all.verts.end(),p.verts.begin(),p.verts.end());
            for (auto sm:p.submeshes) {
                if (!sm.indexCount) continue;
                uint32_t offset=sm.firstIndex;
                sm.firstIndex=uint32_t(all.indices.size());
                for (unsigned j=0; j<sm.indexCount; ++j) all.indices.push_back(base+p.indices[offset+j]);
                all.submeshes.push_back(sm);
                drawPose.push_back(pose);
            }
        };
        for (auto& p:carried) append(p,panel);
        append(intact,intactPane);
        poses.resize(firstShard+window.shards.size());
        flight.resize(poses.size());
        flight[panel]={d.center[0],d.center[1],d.center[2], -3.7f,1.85f,-1.25f, 0.55f,1.6f};
        // Fixed ejecta velocities for a repeatable GPU load. The panel,
        // mirror and each closed shard keep their own persistent geometry.
        unsigned seed=1234;
        auto unit=[&](){ seed=seed*1664525u+1013904223u; return float(seed>>8)*(1.f/16777216.f); };
        unsigned id=firstShard;
        for (auto& piece:window.shards) {
            append(piece.mesh,id);
            const float* c=piece.center;
            flight[id++]={c[0],c[1],c[2], -3.6f-2.f*unit(), 0.05f+2.7f*unit(),
                         (c[2]-window.pane.center[2])*2.0f+unit()-0.5f, 34*unit()-17, 48*unit()-24};
        }
        std::printf("impact fixture %s: %zu constraints, %zu carried parts, %zu preloaded shards, %zu bytes/step\n",
            d.name.c_str(),d.attach.size(),carried.size(),window.shards.size(),poses.size()*sizeof(Pose));
        return true;
    }
    bool step(int frame) {
        if (frame==0) {
            glass->reset(); joints->reset();
            poses[panel]=Pose{};
        }
        if (frame==hit) {
            const auto& a=pieces[door].attach;
            // Separate constraint reactions, not a total hit repeated for each bolt.
            for (size_t j=0; j<a.size(); ++j) {
                auto event=joints->applyImpulse(door,int(j),a[j].breakForce*dt*1.25f,dt);
                if (event!=(j+1==a.size()?vg::BreakEvent::Detached:vg::BreakEvent::Broken)) return false;
            }
            if (joints->connectedToShell(door) || !glass->breakPane(pane)) return false;
            ++releases;
        }
        if (!glass->intact(pane)) {
            float t=(frame-hit+1)*dt;
            poses[panel]=flight[panel].at(t);
            for (size_t i=firstShard; i<poses.size(); ++i) poses[i]=flight[i].at(t);
        }
        return true;
    }
    bool visible(unsigned id) const {
        if (id<intactPane) return true;
        return (id==intactPane)==glass->intact(pane);
    }
};
