// ViewportWidget.h — textured, lit 3D view of a W3D model at hierarchy bind
// pose. Orbit/pan/zoom camera. No animation.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QMatrix4x4>
#include <QOpenGLBuffer>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QVector3D>

#include <memory>
#include <vector>

namespace gui {

class ViewportWidget : public QOpenGLWidget,
                       protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT
public:
    explicit ViewportWidget(QWidget* parent = nullptr);
    ~ViewportWidget() override;

    // Rebuild GPU geometry + textures from the model. Safe to call repeatedly.
    void setModel(const w3d::W3dModel* model, const w3d::TextureLocator* locator);
    // Re-resolve and reload textures only (after a rename / options change).
    void reloadTextures();

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;

private:
    struct GpuMesh {
        QOpenGLBuffer vbo{QOpenGLBuffer::VertexBuffer};
        QOpenGLVertexArrayObject vao;
        int vertexCount = 0;
        QMatrix4x4 model;
        std::string textureName;
        std::unique_ptr<QOpenGLTexture> texture; // null => untextured
    };

    void rebuildGeometry();
    void resetCamera();

    const w3d::W3dModel* model_ = nullptr;
    const w3d::TextureLocator* locator_ = nullptr;

    QOpenGLShaderProgram program_;
    std::vector<std::unique_ptr<GpuMesh>> meshes_;
    bool geometryDirty_ = false;

    // Camera
    QVector3D center_{0, 0, 0};
    float distance_ = 10.0f;
    float yaw_ = 0.6f, pitch_ = 0.4f;
    QPoint lastMouse_;
    QMatrix4x4 proj_;
};

} // namespace gui
