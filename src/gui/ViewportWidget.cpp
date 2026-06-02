#include "ViewportWidget.h"
#include "TextureDecoder.h"

#include <QMouseEvent>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace gui {

namespace {
const char* kVert = R"(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vNormal;
out vec2 vUV;
void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
    vNormal = mat3(uModel) * aNormal;
    vUV = aUV;
}
)";

const char* kFrag = R"(#version 330 core
in vec3 vNormal;
in vec2 vUV;
uniform sampler2D uTex;
uniform int uHasTex;
out vec4 FragColor;
void main() {
    vec3 n = normalize(vNormal);
    vec3 L = normalize(vec3(0.4, 0.7, 0.6));
    float diff = max(dot(n, L), 0.0) * 0.75 + 0.25;
    vec3 base = (uHasTex == 1) ? texture(uTex, vUV).rgb : vec3(0.75);
    FragColor = vec4(base * diff, 1.0);
}
)";
} // namespace

ViewportWidget::ViewportWidget(QWidget* parent) : QOpenGLWidget(parent) {
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setDepthBufferSize(24);
    setFormat(fmt);
}

ViewportWidget::~ViewportWidget() {
    makeCurrent();
    meshes_.clear();
    doneCurrent();
}

void ViewportWidget::setModel(const w3d::W3dModel* model,
                              const w3d::TextureLocator* locator) {
    model_ = model;
    locator_ = locator;
    geometryDirty_ = true;
    if (isValid()) {
        makeCurrent();
        rebuildGeometry();
        resetCamera();
        doneCurrent();
    }
    update();
}

void ViewportWidget::initializeGL() {
    initializeOpenGLFunctions();
    glClearColor(0.15f, 0.16f, 0.18f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    program_.addShaderFromSourceCode(QOpenGLShader::Vertex, kVert);
    program_.addShaderFromSourceCode(QOpenGLShader::Fragment, kFrag);
    program_.link();
    if (geometryDirty_)
        rebuildGeometry();
}

void ViewportWidget::resizeGL(int w, int h) {
    proj_.setToIdentity();
    proj_.perspective(45.0f, h ? float(w) / float(h) : 1.0f, 0.05f, 10000.0f);
}

void ViewportWidget::rebuildGeometry() {
    meshes_.clear();
    if (!model_)
        return;

    QVector3D mn(1e30f, 1e30f, 1e30f), mx(-1e30f, -1e30f, -1e30f);

    for (const auto& mesh : model_->meshes()) {
        auto gm = std::make_unique<GpuMesh>();
        std::array<float, 16> wm = model_->meshWorldMatrix(mesh);
        gm->model = QMatrix4x4(
            wm[0], wm[4], wm[8], wm[12], wm[1], wm[5], wm[9], wm[13], wm[2],
            wm[6], wm[10], wm[14], wm[3], wm[7], wm[11], wm[15]); // row-major ctor

        std::vector<float> verts; // interleaved pos(3) normal(3) uv(2)
        verts.reserve(mesh.triangles.size() * 3 * 8);
        bool hasUV = mesh.texcoords.size() == mesh.vertices.size();
        for (const auto& tri : mesh.triangles) {
            for (int k = 0; k < 3; ++k) {
                uint32_t vi = tri[k];
                if (vi >= mesh.vertices.size())
                    continue;
                const auto& v = mesh.vertices[vi];
                w3d::W3dVectorStruct n{0, 0, 1};
                if (vi < mesh.normals.size())
                    n = mesh.normals[vi];
                float u = 0, vv = 0;
                if (hasUV) {
                    u = mesh.texcoords[vi].U;
                    vv = 1.0f - mesh.texcoords[vi].V; // GL flips V
                }
                verts.insert(verts.end(),
                             {v.X, v.Y, v.Z, n.X, n.Y, n.Z, u, vv});
                // bounds in world space
                QVector3D wp = gm->model * QVector3D(v.X, v.Y, v.Z);
                mn.setX(std::min(mn.x(), wp.x()));
                mn.setY(std::min(mn.y(), wp.y()));
                mn.setZ(std::min(mn.z(), wp.z()));
                mx.setX(std::max(mx.x(), wp.x()));
                mx.setY(std::max(mx.y(), wp.y()));
                mx.setZ(std::max(mx.z(), wp.z()));
            }
        }
        gm->vertexCount = int(verts.size() / 8);
        if (gm->vertexCount == 0)
            continue;

        gm->vao.create();
        gm->vao.bind();
        gm->vbo.create();
        gm->vbo.bind();
        gm->vbo.allocate(verts.data(), int(verts.size() * sizeof(float)));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              (void*)(6 * sizeof(float)));
        gm->vao.release();
        gm->vbo.release();

        if (!mesh.textures.empty())
            gm->textureName = mesh.textures.front().name;
        meshes_.push_back(std::move(gm));
    }

    if (mx.x() >= mn.x()) {
        center_ = (mn + mx) * 0.5f;
        distance_ = std::max((mx - mn).length() * 1.2f, 1.0f);
    }
    reloadTextures();
}

void ViewportWidget::reloadTextures() {
    if (!locator_)
        return;
    if (isValid())
        makeCurrent();
    for (auto& gm : meshes_) {
        gm->texture.reset();
        if (gm->textureName.empty())
            continue;
        std::string path = locator_->resolve(gm->textureName);
        if (path.empty())
            continue;
        QImage img = decodeTexture(QString::fromStdString(path));
        if (img.isNull())
            continue;
        gm->texture = std::make_unique<QOpenGLTexture>(img.mirrored(false, false));
        gm->texture->setMinificationFilter(QOpenGLTexture::LinearMipMapLinear);
        gm->texture->setMagnificationFilter(QOpenGLTexture::Linear);
        gm->texture->setWrapMode(QOpenGLTexture::Repeat);
    }
    update();
}

void ViewportWidget::resetCamera() {
    yaw_ = 0.6f;
    pitch_ = 0.4f;
}

void ViewportWidget::paintGL() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (meshes_.empty() || !program_.isLinked())
        return;

    // W3D models are Z-up: orbit in the XY plane with Z as the vertical axis.
    QVector3D eye(center_.x() + distance_ * std::cos(pitch_) * std::cos(yaw_),
                  center_.y() + distance_ * std::cos(pitch_) * std::sin(yaw_),
                  center_.z() + distance_ * std::sin(pitch_));
    QMatrix4x4 view;
    view.lookAt(eye, center_, QVector3D(0, 0, 1));

    program_.bind();
    for (auto& gm : meshes_) {
        QMatrix4x4 mvp = proj_ * view * gm->model;
        program_.setUniformValue("uMVP", mvp);
        program_.setUniformValue("uModel", gm->model);
        bool tex = gm->texture != nullptr;
        program_.setUniformValue("uHasTex", tex ? 1 : 0);
        if (tex) {
            gm->texture->bind(0);
            program_.setUniformValue("uTex", 0);
        }
        gm->vao.bind();
        glDrawArrays(GL_TRIANGLES, 0, gm->vertexCount);
        gm->vao.release();
    }
    program_.release();
}

void ViewportWidget::mousePressEvent(QMouseEvent* e) {
    lastMouse_ = e->pos();
}

void ViewportWidget::mouseMoveEvent(QMouseEvent* e) {
    QPoint d = e->pos() - lastMouse_;
    lastMouse_ = e->pos();
    if (e->buttons() & Qt::LeftButton) {
        yaw_ -= d.x() * 0.01f;
        pitch_ += d.y() * 0.01f;
        const float lim = 1.55f;
        pitch_ = std::clamp(pitch_, -lim, lim);
        update();
    } else if (e->buttons() & Qt::RightButton) {
        // pan in the Z-up frame: screen-right lies in the XY plane, screen-up is Z
        QVector3D right(-std::sin(yaw_), std::cos(yaw_), 0);
        QVector3D up(0, 0, 1);
        float s = distance_ * 0.0015f;
        center_ -= right * (d.x() * s);
        center_ += up * (d.y() * s);
        update();
    }
}

void ViewportWidget::wheelEvent(QWheelEvent* e) {
    float f = std::pow(0.9f, e->angleDelta().y() / 120.0f);
    distance_ = std::clamp(distance_ * f, 0.1f, 100000.0f);
    update();
}

} // namespace gui
