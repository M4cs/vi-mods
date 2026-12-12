// Local build-time reader. Linked to sixng-core 0.49.0 under GPL, separate from the game DLL.
// SPDX-License-Identifier: GPL-3.0-only
use sixng_core::{drawable,resource::Resource,scan::Entry};
use std::{io::{Write,BufWriter},fs,env,path::Path};
use serde_json::json;
fn main(){
    let args:Vec<_>=env::args().collect();
    let entries:Vec<Entry>=serde_json::from_slice(&fs::read(&args[2]).unwrap()).unwrap();
    let folder=Path::new(&args[3]);
    fs::create_dir_all(folder).unwrap();
    for e in &entries {
        let Some(name)=&e.name else {continue};
        let file=folder.join(format!("{}.mesh",name));
        if file.is_file(){continue}
        let Ok(r)=Resource::load(Path::new(&args[1]),e) else {continue};
        let info=drawable::describe(&r);
        let discs=sixng_core::bounds::wheel_discs(&r);
        let mut mounts=vec![];
        for bone in &info.skeleton{
            if !bone.name.starts_with("wheel_"){continue}
            if let Some(p)=bone.pivot{
                let mut mount=json!({"bone":bone.name,"pivot":p});
                for d in &discs {
                    if (p[0]-d.centre[0]).abs()<0.155&&(p[1]-d.centre[1]).abs()<0.04&&(p[2]-d.centre[2]).abs()<0.04&&d.radius as f64>mount["radius"].as_f64().unwrap_or(0.0){
                        mount=json!({"bone":bone.name,"pivot":p,"centre":d.centre,"radius":d.radius,"half_width":d.half_width});
                    }
                }
                mounts.push(mount)
            }
        }
        let lod=info.models.iter().filter(|m| !m.part).map(|m|m.lod).min().unwrap_or(0);
        let mut out=BufWriter::new(fs::File::create(file).unwrap());
        writeln!(out,"{}",json!({"wheel_mounts":mounts})).unwrap();
        let slice=|i:usize|{let b=&info.buffers[i];&r.gfx[b.gfx_off as usize..((b.gfx_off+b.bytes) as usize).min(r.gfx.len())]};
        for md in &info.models{
            if md.part||md.lod!=lod {continue}
            for (k,&i) in md.geometries.iter().enumerate(){
                let geo=&info.geometries[i];
                let Some(header)=info.buffers[geo.vertex_buffer].mesh_blob.as_ref() else{continue};
                let mesh=drawable::decode_mesh(slice(geo.vertex_buffer),header,slice(geo.index_buffer));
                if mesh.indices.is_empty(){continue}
                let mat=md.shader_indices.get(k).and_then(|&s|info.shaders.get(s as usize)).map(|s|s.name_hash.as_str()).unwrap_or("unknown");
                writeln!(out,"{} {} {}",mat,mesh.positions.len(),mesh.indices.len()).unwrap();
                for (k,p) in mesh.positions.iter().enumerate(){
                    let n=mesh.normals.as_ref().and_then(|n|n.get(k)).copied().unwrap_or([0.;3]);
                    for a in [p[0],p[2],-p[1],n[0],n[2],-n[1]] {out.write_all(&a.to_le_bytes()).unwrap();}
                }
                for i in mesh.indices {out.write_all(&i.to_le_bytes()).unwrap();}
            }
        }
        println!("{}",name);
    }
}
