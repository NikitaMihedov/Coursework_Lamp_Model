#include "Render.h"
#include "GUItextRectangle.h"
#include "MyShaders.h"
#include "ObjLoader.h"
#include "Texture.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <iomanip>
#include <iostream>
#include <sstream>


#include "debout.h"

// Внутренняя логика "движка"
#include "MyOGL.h"
extern OpenGL gl;
#include "Light.h"
Light light;
#include "Camera.h"
Camera camera;

bool texturing = true;
bool lightning = true;
bool alpha = false;
float legBend = 0.0f; // Моя
int on = 1;

// Переключение режимов освещения, текстурирования, альфа-наложения
void switchModes(OpenGL* sender, KeyEventArg arg)
{
    // Конвертируем код клавиши в букву
    auto key = LOWORD(MapVirtualKeyA(arg.key, MAPVK_VK_TO_CHAR));

    switch (key)
    {
    case 'L':
        lightning = !lightning;
        break;
    case 'T':
        texturing = !texturing;
        break;
    case 'A':
        alpha = !alpha;
        break;
    case '1': 
        legBend = 0.5f; 
        break;
    case '2': 
        legBend = 1.0f; 
        break;
    case '3':
        legBend = 1.5f;
        break;
    case '4':
        legBend = 2.0f;
        break;
    case '5':
        legBend = 0.0f;
        break;
    case '6':
        on = 0;
        break;
    case '7':
        on = 1;
        break;
    }

}

// Умножение матриц c[M1][N1] = a[M1][N1] * b[M2][N2]
template <typename T, int M1, int N1, int M2, int N2> void MatrixMultiply(const T* a, const T* b, T* c)
{
    for (int i = 0; i < M1; ++i)
    {
        for (int j = 0; j < N2; ++j)
        {
            c[i * N2 + j] = T(0);
            for (int k = 0; k < N1; ++k)
            {
                c[i * N2 + j] += a[i * N1 + k] * b[k * N2 + j];
            }
        }
    }
}

// Текстовый прямоугольник в верхнем правом углу.
// OGL не предоставляет возможности для хранения текста;
// внутри этого класса создается картинка с текстом (через GDI),
// в виде текстуры накладывается на прямоугольник и рисуется на экране.
// Это самый простой, но очень неэффективный способ написать что-либо на экране.
GuiTextRectangle text;

// ID для текстуры
GLuint texId;

ObjModel f;

Shader cassini_sh;
Shader phong_sh;
Shader vb_sh;
Shader simple_texture_sh;

Texture stankin_tex, vb_tex, monkey_tex;

// Выполняется один раз перед первым рендером
void initRender()
{
    // Настройка шейдеров
    cassini_sh.VshaderFileName = "shaders/v.vert";
    cassini_sh.FshaderFileName = "shaders/cassini.frag";
    cassini_sh.LoadShaderFromFile();
    cassini_sh.Compile();

    phong_sh.VshaderFileName = "shaders/v.vert";
    phong_sh.FshaderFileName = "shaders/light.frag";
    phong_sh.LoadShaderFromFile();
    phong_sh.Compile();

    vb_sh.VshaderFileName = "shaders/v.vert";
    vb_sh.FshaderFileName = "shaders/vb.frag";
    vb_sh.LoadShaderFromFile();
    vb_sh.Compile();

    simple_texture_sh.VshaderFileName = "shaders/v.vert";
    simple_texture_sh.FshaderFileName = "shaders/textureShader.frag";
    simple_texture_sh.LoadShaderFromFile();
    simple_texture_sh.Compile();

    stankin_tex.LoadTexture("textures/stankin.png");
    vb_tex.LoadTexture("textures/vb.png");
    monkey_tex.LoadTexture("textures/monkey.png");

    f.LoadModel("models//monkey.obj_m");
    //==============НАСТРОЙКА ТЕКСТУР================
    // 4 байта на хранение пикселя
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    //================НАСТРОЙКА КАМЕРЫ======================
    camera.caclulateCameraPos();

    // привязываем камеру к событиям "движка"
    gl.WheelEvent.reaction(&camera, &Camera::Zoom);
    gl.MouseMovieEvent.reaction(&camera, &Camera::MouseMovie);
    gl.MouseLeaveEvent.reaction(&camera, &Camera::MouseLeave);
    gl.MouseLdownEvent.reaction(&camera, &Camera::MouseStartDrag);
    gl.MouseLupEvent.reaction(&camera, &Camera::MouseStopDrag);
    //==============НАСТРОЙКА СВЕТА===========================
    // Привязываем свет к событиям "движка"
    gl.MouseMovieEvent.reaction(&light, &Light::MoveLight);
    gl.KeyDownEvent.reaction(&light, &Light::StartDrug);
    gl.KeyUpEvent.reaction(&light, &Light::StopDrug);
    //========================================================
    //====================Прочее==============================
    gl.KeyDownEvent.reaction(switchModes);
    text.setSize(512, 180);
    //========================================================

    camera.setPosition(2, 1.5, 1.5);
}

float view_matrix[16];
double full_time = 0;
int location = 0;

void Render(double delta_time)
{
    full_time += delta_time;

    // Настройка камеры и света
    if (gl.isKeyPressed('F')) // если нажата F - свет из камеры
    {
        light.SetPosition(camera.x(), camera.y(), camera.z());
    }
    camera.SetUpCamera();
    // Забираем матрицу MODELVIEW сразу после установки камеры,
    // так как в ней отсутствуют трансформации glRotate
    glGetFloatv(GL_MODELVIEW_MATRIX, view_matrix);

    light.SetUpLight();

    // Рисуем оси
    gl.DrawAxes();

    glBindTexture(GL_TEXTURE_2D, 0);

    // Включаем нормализацию нормалей
    // чтобы glScaled не влияли на них.

    glEnable(GL_NORMALIZE);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);

    // Переключаем режимы (см void switchModes(OpenGL *sender, KeyEventArg arg))
    if (lightning)
        glEnable(GL_LIGHTING);
    if (texturing)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0); // Сбрасываем текущую текстуру
    }

    if (alpha)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    //=============НАСТРОЙКА МАТЕРИАЛА==============

    // Настройка материала, все что рисуется ниже будет иметь этот материал.
    // Массивы с настройками материала
    float amb[] = { 0.2, 0.2, 0.1, 1. };
    float dif[] = { 0.4, 0.65, 0.5, 1. };
    float spec[] = { 0.9, 0.8, 0.3, 1. };
    float sh = 0.2f * 256;

    // Фоновая
    glMaterialfv(GL_FRONT, GL_AMBIENT, amb);
    // Дифузная
    glMaterialfv(GL_FRONT, GL_DIFFUSE, dif);
    // Зеркальная
    glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
    // Размер блика
    glMaterialf(GL_FRONT, GL_SHININESS, sh);

    // Сглаживание освещения
    glShadeModel(GL_SMOOTH); // закраска по Гуро
    //(GL_SMOOTH - плоская закраска)

//============ РИСОВАТЬ ТУТ ==============

// Квадратик станкина

// Рисуем квадратик с овалом Кассини!

    cassini_sh.UseShader();

    location = glGetUniformLocationARB(cassini_sh.program, "Time");
    glUniform1fARB(location, full_time);
    location = glGetUniformLocationARB(cassini_sh.program, "size");
    glUniform2fARB(location, 100, 100);

    // Квадратик с освещением
    phong_sh.UseShader();

    float light_pos[4] = { light.x(), light.y(), light.z(), 1 };
    float light_pos_v[4];

    // переносим координаты света в видовые координаты
    MatrixMultiply<float, 1, 4, 4, 4>(light_pos, view_matrix, light_pos_v);

    location = glGetUniformLocationARB(phong_sh.program, "Ia");
    glUniform3fARB(location, 1, 1, 1);
    location = glGetUniformLocationARB(phong_sh.program, "Id");
    glUniform3fARB(location, 1, 1, 1);
    location = glGetUniformLocationARB(phong_sh.program, "Is");
    glUniform3fARB(location, 1, 1, 1);

    location = glGetUniformLocationARB(phong_sh.program, "ma");
    glUniform3fARB(location, 0.1, 0.1, 0.1);
    location = glGetUniformLocationARB(phong_sh.program, "md");
    glUniform3fARB(location, 0.6, 0.6, 0.6);
    location = glGetUniformLocationARB(phong_sh.program, "ms");
    glUniform4fARB(location, 0, 1, 0, 300);

    location = glGetUniformLocationARB(phong_sh.program, "light_pos_v");
    glUniform3fvARB(location, 1, light_pos_v);

    //===============================================

    // Сбрасываем все трансформации
    glLoadIdentity();
    camera.SetUpCamera();
    Shader::DontUseShaders();
    // Рисуем источник света
    light.DrawLightGizmo();

    //================Сообщение в верхнем левом углу=======================
    glActiveTexture(GL_TEXTURE0);
    // Переключаемся на матрицу проекции
    glMatrixMode(GL_PROJECTION);
    // Сохраняем текущую матрицу проекции с перспективным преобразованием
    glPushMatrix();
    // Загружаем единичную матрицу в матрицу проекции
    glLoadIdentity();

    // Устанавливаем матрицу параллельной проекции
    glOrtho(0, gl.getWidth() - 1, 0, gl.getHeight() - 1, 0, 1);

    // Переключаемся на матрицу MODELVIEW
    glMatrixMode(GL_MODELVIEW);
    // Сохраняем матрицу
    glPushMatrix();
    // Сбрасываем все трансформации и настройки камеры загрузкой единичной матрицы
    glLoadIdentity();

    // Нарисованное тут находится в 2D системе координат
    // Нижний левый угол окна - точка (0,0)
    // Верхний правый угол (ширина_окна - 1, высота_окна - 1)

    std::wstringstream ss;
    ss << std::fixed << std::setprecision(3) << "T - " << (texturing ? L"[вкл]выкл" : L"вкл[выкл]") << L" текстур\n"
        << "L - " << (lightning ? L"[вкл]выкл" : L"вкл[выкл]") << L" освещение\n"
        << "A - " << (alpha ? L"[вкл]выкл" : L"вкл[выкл]") << L" альфа-наложение\n"
        << L"F - переместить свет в позицию камеры\n"
        << L"G - двигать свет по горизонтали\n"
        << L"G+ЛКМ - двигать свет по вертикали\n"
        << L"Координаты света: (" << std::setw(7) << light.x() << "," << std::setw(7) << light.y() << "," << std::setw(7)
        << light.z() << ")\n"
        << L"Координаты камеры: (" << std::setw(7) << camera.x() << "," << std::setw(7) << camera.y() << ","
        << std::setw(7) << camera.z() << ")\n"
        << L"Параметры камеры: R=" << std::setw(7) << camera.distance() << ", fi1=" << std::setw(7) << camera.fi1()
        << ", fi2=" << std::setw(7) << camera.fi2() << '\n'
        << L"delta_time: " << std::setprecision(5) << delta_time << '\n'
        << L"full_time: " << std::setprecision(2) << full_time << std::endl;

    text.setPosition(10, gl.getHeight() - 10 - 180);
    text.setText(ss.str().c_str());
    text.Draw();

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();

    double old_width;
    glGetDoublev(GL_LINE_WIDTH, &old_width);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);


    //Основание
    double M_PI_2 = 1.5;
    double M_PI = 3.14;
    int samples_1 = 50, samples_2 = 30;
    double arg_min_1 = -M_PI_2, arg_max_1 = M_PI_2;
    double arg_min_2 = -M_PI, arg_max_2 = M_PI;
    double step_1 = (arg_max_1 - arg_min_1) / (samples_1 - 1);
    double step_2 = (arg_max_2 - arg_min_2) / (samples_2 - 1);
    double a = 0.5, b = 0.5, c = 0.125;

    glBegin(GL_QUADS);
    for (int i = 0; i < samples_2 - 1; ++i) 
    {
        double theta = arg_min_2 + i * step_2;
        double theta_next = theta + step_2;
        for (int j = 0; j < samples_1 - 1; ++j) 
        {
            double phi = arg_min_1 + j * step_1;
            double phi_next = phi + step_1;
            double x1 = a * cos(theta) * cos(phi);
            double y1 = b * sin(phi);
            double z1 = c * sin(theta) * cos(phi);
            double x2 = a * cos(theta_next) * cos(phi);
            double y2 = b * sin(phi);
            double z2 = c * sin(theta_next) * cos(phi);
            double x3 = a * cos(theta_next) * cos(phi_next);
            double y3 = b * sin(phi_next);
            double z3 = c * sin(theta_next) * cos(phi_next);
            double x4 = a * cos(theta) * cos(phi_next);
            double y4 = b * sin(phi_next);
            double z4 = c * sin(theta) * cos(phi_next);

            double nx1 = x1 / (a * a),ny1 = y1 / (b * b), nz1 = z1 / (c * c);
            double len1 = sqrt(nx1 * nx1 + ny1 * ny1 + nz1 * nz1);
            if (len1 > 0) { nx1 /= len1; ny1 /= len1; nz1 /= len1; }
            double nx2 = x2 / (a * a), ny2 = y2 / (b * b), nz2 = z2 / (c * c);
            double len2 = sqrt(nx2 * nx2 + ny2 * ny2 + nz2 * nz2);
            if (len2 > 0) { nx2 /= len2; ny2 /= len2; nz2 /= len2; }
            double nx3 = x3 / (a * a), ny3 = y3 / (b * b), nz3 = z3 / (c * c);
            double len3 = sqrt(nx3 * nx3 + ny3 * ny3 + nz3 * nz3);
            if (len3 > 0) { nx3 /= len3; ny3 /= len3; nz3 /= len3; }
            double nx4 = x4 / (a * a), ny4 = y4 / (b * b), nz4 = z4 / (c * c);
            double len4 = sqrt(nx4 * nx4 + ny4 * ny4 + nz4 * nz4);
            if (len4 > 0) { nx4 /= len4; ny4 /= len4; nz4 /= len4; }

            glNormal3d(nx1, ny1, nz1); glVertex3d(x1, y1, z1);
            glNormal3d(nx2, ny2, nz2); glVertex3d(x2, y2, z2);
            glNormal3d(nx3, ny3, nz3); glVertex3d(x3, y3, z3);
            glNormal3d(nx4, ny4, nz4); glVertex3d(x4, y4, z4);
        }
    }
    glEnd();

    // Цилиндр 1
    glPushMatrix();
    double baseZ = c;
    double heightStatic = 2.0;
    double radiusStatic = 0.125;
    double cylinderCenterZ = baseZ + heightStatic / 2.0;
    glTranslated(0, 0, cylinderCenterZ);

    int slicesStatic = 36;

    glBegin(GL_QUADS);
    for (int i = 0; i < slicesStatic; ++i) 
    {
        double angle = 2 * M_PI * i / slicesStatic;
        double next = 2 * M_PI * (i + 1) / slicesStatic;
        double x1 = radiusStatic * cos(angle), y1 = radiusStatic * sin(angle);
        double x2 = radiusStatic * cos(next), y2 = radiusStatic * sin(next);
        double zBottom = -heightStatic / 2, zTop = heightStatic / 2;
        glNormal3d(cos(angle), sin(angle), 0);
        glVertex3d(x1, y1, zBottom);
        glVertex3d(x2, y2, zBottom);
        glNormal3d(cos(next), sin(next), 0);
        glVertex3d(x2, y2, zTop);
        glVertex3d(x1, y1, zTop);
    }
    glEnd();
    // Верхняя крышка
    glBegin(GL_TRIANGLE_FAN);
    glNormal3d(0, 0, 1); glVertex3d(0, 0, heightStatic / 2);
    for (int i = 0; i <= slicesStatic; ++i) 
    {
        double angle = 2 * M_PI * i / slicesStatic;
        glVertex3d(radiusStatic * cos(angle), radiusStatic * sin(angle), heightStatic / 2);
    }
    glEnd();
    // Нижняя крышка
    glBegin(GL_TRIANGLE_FAN);
    glNormal3d(0, 0, -1); glVertex3d(0, 0, -heightStatic / 2);
    for (int i = 0; i <= slicesStatic; ++i) 
    {
        double angle = 2 * M_PI * i / slicesStatic;
        glVertex3d(radiusStatic * cos(angle), radiusStatic * sin(angle), -heightStatic / 2);
    }
    glEnd();

    // Шар 1
    glPushMatrix();
    glTranslated(0, 0, heightStatic / 2);
    GLUquadric* quad1 = gluNewQuadric();
    gluQuadricNormals(quad1, GLU_SMOOTH);
    gluSphere(quad1, 0.37, 36, 18);
    gluDeleteQuadric(quad1);
    glPopMatrix();

    // Цилиндр 2
    glPushMatrix();
    glTranslated(0, 0, heightStatic+0.5);

    double radius = 0.125;
    double height = 2.5;
    int slices = 36, stacks = 30;

    glBegin(GL_QUADS);
    for (int i = 0; i < stacks; ++i) 
    {
        double z0 = -height / 2 + (height / stacks) * i;
        double z1 = z0 + height / stacks;
        double offset0 = legBend * ((z0 + height / 2) / height);
        double offset1 = legBend * ((z1 + height / 2) / height);
        for (int j = 0; j < slices; ++j) 
        {
            double angle = 2 * M_PI * j / slices;
            double next = 2 * M_PI * (j + 1) / slices;
            double x1 = radius * cos(angle), y1 = radius * sin(angle);
            double x2 = radius * cos(next), y2 = radius * sin(next);
            double v1x = x1 + offset0, v1y = y1, v1z = z0;
            double v2x = x2 + offset0, v2y = y2, v2z = z0;
            double v3x = x2 + offset1, v3y = y2, v3z = z1;
            double v4x = x1 + offset1, v4y = y1, v4z = z1;
            double nx = (v2y - v1y) * (v3z - v1z) - (v2z - v1z) * (v3y - v1y);
            double ny = (v2z - v1z) * (v3x - v1x) - (v2x - v1x) * (v3z - v1z);
            double nz = (v2x - v1x) * (v3y - v1y) - (v2y - v1y) * (v3x - v1x);
            double len = sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 0) 
            { 
                nx /= len; 
                ny /= len; 
                nz /= len; 
            }
            glNormal3d(nx, ny, nz);
            glVertex3d(v1x, v1y, v1z);
            glVertex3d(v2x, v2y, v2z);
            glVertex3d(v3x, v3y, v3z);
            glVertex3d(v4x, v4y, v4z);
        }
    }
    glEnd();
    // Верхняя крышка 
    glBegin(GL_TRIANGLE_FAN);
    glNormal3d(0, 0, 1); glVertex3d(legBend, 0, height / 2);
    for (int i = 0; i <= slices; ++i) 
    {
        double angle = 2 * M_PI * i / slices;
        glVertex3d(radius * cos(angle) + legBend, radius * sin(angle), height / 2);
    }
    glEnd();
    // Нижняя крышка
    glBegin(GL_TRIANGLE_FAN);
    glNormal3d(0, 0, -1); glVertex3d(0, 0, -height / 2);
    for (int i = 0; i <= slices; ++i) 
    {
        double angle = 2 * M_PI * i / slices;
        glVertex3d(radius * cos(angle), radius * sin(angle), -height / 2);
    }
    glEnd();

    // Шар 2
    glPushMatrix();
    glTranslated(legBend, 0, height / 2);
    GLUquadric* quad2 = gluNewQuadric();
    gluQuadricNormals(quad2, GLU_SMOOTH);
    gluSphere(quad2, 0.37, 36, 18);
    gluDeleteQuadric(quad2);

    // Прямоугольник
    double rectWidth = 1.6, rectDepth = 0.4, rectHeight = 0.3;
    double radiusSphere = 0.37;
    double rectX = radiusSphere + rectWidth / 2;
    double rectY = 0.0;
    double rectZ = 0.0;
    glPushMatrix();
    glTranslated(rectX, rectY, rectZ);
    double w2 = rectWidth / 2, d2 = rectDepth / 2, h2 = rectHeight / 2;
    glBegin(GL_TRIANGLES);
    glNormal3d(0, 0, 1);
    glVertex3d(-w2, -d2, h2); 
    glVertex3d(w2, -d2, h2); 
    glVertex3d(w2, d2, h2);
    glVertex3d(-w2, -d2, h2); 
    glVertex3d(w2, d2, h2); 
    glVertex3d(-w2, d2, h2);

    glNormal3d(0, 0, -1);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(w2, -d2, -h2); 
    glVertex3d(w2, d2, -h2);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(w2, d2, -h2); 
    glVertex3d(-w2, d2, -h2);

    glNormal3d(-1, 0, 0);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(-w2, -d2, h2); 
    glVertex3d(-w2, d2, h2);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(-w2, d2, h2); 
    glVertex3d(-w2, d2, -h2);

    glNormal3d(1, 0, 0);
    glVertex3d(w2, -d2, -h2); 
    glVertex3d(w2, -d2, h2); 
    glVertex3d(w2, d2, h2);
    glVertex3d(w2, -d2, -h2); 
    glVertex3d(w2, d2, h2); 
    glVertex3d(w2, d2, -h2);

    glNormal3d(0, -1, 0);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(w2, -d2, -h2); 
    glVertex3d(w2, -d2, h2);
    glVertex3d(-w2, -d2, -h2); 
    glVertex3d(w2, -d2, h2); 
    glVertex3d(-w2, -d2, h2);

    glNormal3d(0, 1, 0);
    glVertex3d(-w2, d2, -h2); 
    glVertex3d(w2, d2, -h2); 
    glVertex3d(w2, d2, h2);
    glVertex3d(-w2, d2, -h2); 
    glVertex3d(w2, d2, h2); 
    glVertex3d(-w2, d2, h2);

    glEnd();
    glPopMatrix();

    glPopMatrix();
    glPopMatrix();
    glPopMatrix();

    glLineWidth(old_width);

    const int numSpheres = 5;
    const double maxY = 3.2;
    const double minY = 0.0;
    const double speed = 1.2;
    const double radius2 = 0.1;

    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 0.0f);

    for (int i = 0; i < numSpheres; i++) 
    {
        double xOffset = -0.6 + i * 0.3;
        double yOffset = 0.0;
        double phaseShift = i * 1.2;
        double z = minY + (maxY - minY) * (sin(full_time * speed + phaseShift) * 0.5 + 0.5);

        glPushMatrix();
        glTranslated(1.0 + xOffset+ legBend, yOffset, z);
        GLUquadric* quad = gluNewQuadric();
        gluQuadricNormals(quad, GLU_SMOOTH);
        gluSphere(quad, radius2* on, 30, 30);
        gluDeleteQuadric(quad);
        glPopMatrix();
    }

    glEnable(GL_LIGHTING);

    int segments = 100;
    double length = 5.0;
    double amplitude = 0.5;
    double speed2 = 2.0;
    double waves = 3.0;

    glDisable(GL_LIGHTING);
    glLineWidth(3.0f);
    glColor3f(1.0f, 1.0f, 0.0f);

    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= segments; i++) 
    {
        double t = (double)i / segments;
        double x = -length / 20 + t * length;
        double y = amplitude * sin(x * waves + full_time * speed2);
        double z = 0;
        glVertex3d(x*on+ legBend, y * on, z * on);
    }
    glEnd();

    glEnable(GL_LIGHTING);
}