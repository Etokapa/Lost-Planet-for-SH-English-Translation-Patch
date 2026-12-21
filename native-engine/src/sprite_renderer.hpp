// Included after the OpenGL model implementation. Original 3D effects use
// atlas UVs in logical pixels, independent of replacement image dimensions.
struct SpriteRenderer {
    static constexpr std::size_t maxQuads=lp::weaponMarkerQuadCount;
    GLuint vao{},vbo{};std::array<GLuint,3> textures{};std::array<std::array<int,2>,3> logical{};
    void load(const fs::path& root,const lp::Json& manifest){
        for(int i=0;i<3;i++){const auto& entry=lp::assetByKey(manifest.at("textures"),lp::effectAtlasKeys[i]);
            textures[i]=loadTexture(root,entry);logical[i]={entry.at("logicalWidth"),entry.at("logicalHeight")};}
        genVertexArrays(1,&vao);genBuffers(1,&vbo);bindVertexArray(vao);bindBuffer(GL_ARRAY_BUFFER,vbo);
        bufferData(GL_ARRAY_BUFFER,maxQuads*6*sizeof(Vertex),nullptr,GL_DYNAMIC_DRAW);
        enableVertexAttribArray(0);vertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
        enableVertexAttribArray(1);vertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(3*sizeof(float)));
        enableVertexAttribArray(2);vertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(5*sizeof(float)));
    }
    void draw(GLuint program,const std::array<float,16>& vp,lp::Vec3 position,double yaw,const lp::SpriteSpec& spec){
        double co=std::cos(yaw),si=std::sin(yaw);
        double xs[]{spec.left,spec.left,spec.right,spec.right},ys[]{spec.top,spec.bottom,spec.bottom,spec.top};
        std::array<lp::Vec3,4> points;
        for(int i=0;i<4;i++)points[i]={position.x+co*xs[i],position.y+ys[i],position.z+si*xs[i]};
        quad(program,vp,points,spec);
    }
    void quad(GLuint program,const std::array<float,16>& vp,const std::array<lp::Vec3,4>& points,const lp::SpriteSpec& spec){
        quads(program,vp,std::span{&points,1},spec);
    }
    void quads(GLuint program,const std::array<float,16>& vp,std::span<const std::array<lp::Vec3,4>> batch,const lp::SpriteSpec& spec){
        if(batch.empty())return;
        if(batch.size()>maxQuads)throw std::runtime_error("Sprite batch exceeds buffer capacity");
        auto dimensions=logical.at(spec.atlas);
        const double u0=spec.u+(spec.width==1?.5:0),u1=u0+spec.width-1;
        const double v0=spec.v+(spec.height==1?.5:0),v1=v0+spec.height-1;
        const double us[]{u0,u0,u1,u1},vs[]{v0,v1,v1,v0};
        std::array<Vertex,maxQuads*6> vertices;
        constexpr int indices[]{0,1,2,0,2,3};
        size_t count=0;
        for(const auto& points:batch)for(int i:indices)vertices[count++]={static_cast<float>(points[i].x),static_cast<float>(points[i].y),
            static_cast<float>(points[i].z),static_cast<float>(us[i]/dimensions[0]),static_cast<float>(vs[i]/dimensions[1]),1,1,1,spec.blend==lp::SpriteBlend::HalfAdd?.5f:1.f};
        useProgram(program);configureBlend(program,spec.blend==lp::SpriteBlend::Half?32:64);
        uniformMatrix4fv(getUniformLocation(program,"mvp"),1,GL_FALSE,vp.data());uniform1i(getUniformLocation(program,"textured"),1);
        glBindTexture(GL_TEXTURE_2D,textures.at(spec.atlas));bindVertexArray(vao);bindBuffer(GL_ARRAY_BUFFER,vbo);
        bufferSubData(GL_ARRAY_BUFFER,0,count*sizeof(Vertex),vertices.data());glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(count));
    }
    void anchor(GLuint program,const std::array<float,16>& vp,const std::array<lp::Vec3,4>& points){
        std::array<Vertex,4> corners;constexpr int u[]{240,243,243,240},v[]{240,240,243,243};
        for(int i=0;i<4;i++)corners[i]={static_cast<float>(points[i].x),static_cast<float>(points[i].y),static_cast<float>(points[i].z),
            float(u[i])/logical[0][0],float(v[i])/logical[0][1],1,1,1,1};
        std::array<Vertex,6> vertices{corners[0],corners[1],corners[2],corners[0],corners[2],corners[3]};
        useProgram(program);configureBlend(program,32);uniformMatrix4fv(getUniformLocation(program,"mvp"),1,GL_FALSE,vp.data());uniform1i(getUniformLocation(program,"textured"),1);
        glBindTexture(GL_TEXTURE_2D,textures[0]);bindVertexArray(vao);bindBuffer(GL_ARRAY_BUFFER,vbo);bufferSubData(GL_ARRAY_BUFFER,0,sizeof(vertices),vertices.data());glDrawArrays(GL_TRIANGLES,0,6);
    }
    void release(){for(auto texture:textures)if(texture)glDeleteTextures(1,&texture);textures={};
        if(vbo)deleteBuffers(1,&vbo);if(vao)deleteVertexArrays(1,&vao);vbo=vao=0;}
};
