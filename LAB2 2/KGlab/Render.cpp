#include "Render.h"
#include "GUItextRectangle.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <iomanip>
#include <iostream>
#include <sstream>


#ifdef _DEBUG
#include <Debugapi.h>
struct debug_print
{
    template <class C> debug_print& operator<<(const C& a)
    {
        OutputDebugStringA((std::stringstream() << a).str().c_str());
        return *this;
    }
} debout;
#else
struct debug_print
{
    template <class C> debug_print& operator<<(const C& a)
    {
        return *this;
    }
} debout;
#endif

// Библиотека для разгрузки изображений
// https://github.com/nothings/stb
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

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

// Выполняется один раз перед первым рендером
void initRender()
{
    //==============НАСТРОЙКА ТЕКСТУР================
    // 4 байта на хранение пикселя
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // Генерируем ID текстуры
    glGenTextures(1, &texId);

    // Делаем текущую текстуру активной
    glBindTexture(GL_TEXTURE_2D, texId);

    int x, y, n;

    // Загружаем картинку
    // см. #include "stb_image.h"
    unsigned char* data = stbi_load("texture.png", &x, &y, &n, 4);
    // x - ширина изображения
    // y - высота изображения
    // n - количество каналов
    // 4 - нужное нам количество каналов
    // Пиксели будут хранится в памяти [R-G-B-A]-[R-G-B-A]-[.....
    //  по 4 байта на пиксель - по байту на канал
    // Пустые каналы будут равны 255

    // Картинка хранится в памяти перевернутой
    // так как ее начало в левом верхнем углу;
    // по этому мы ее переворачиваем -
    // меняем первую строку с последней,
    // вторую с предпоследней, и.т.д.
    unsigned char* _tmp = new unsigned char[x * 4];
    for (int i = 0; i < y / 2; ++i)
    {
        std::memcpy(_tmp, data + i * x * 4, x * 4);                       // переносим строку i в tmp
        std::memcpy(data + i * x * 4, data + (y - 1 - i) * x * 4, x * 4); // (y-1-i)я строка -> iя строка
        std::memcpy(data + (y - 1 - i) * x * 4, _tmp, x * 4);             // tmp -> (y-1-i)я строка
    }
    delete[] _tmp;

    // Загрузка изображения в видеопамять
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

    // Выгрузка изображения из оперативной памяти
    stbi_image_free(data);

    // Настройка режима наложения текстур
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    // GL_REPLACE -- полная замена политога текстурой
    // Настройка тайлинга
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    // Настройка фильтрации
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    //======================================================

    //================НАСТРОЙКА КАМЕРЫ======================
    camera.caclulateCameraPos();

    // Привязываем камеру к событиям "движка"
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

void Render(double delta_time)
{
    glEnable(GL_DEPTH_TEST);

    // Настройка камеры и света
    if (gl.isKeyPressed('F')) // если нажата F - свет из камеры
    {
        light.SetPosition(camera.x(), camera.y(), camera.z());
    }
    camera.SetUpCamera();
    light.SetUpLight();

    // Рисуем оси
    gl.DrawAxes();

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
    float amb[] = {0.2, 0.2, 0.1, 1.};
    float dif[] = {0.4, 0.65, 0.5, 1.};
    float spec[] = {0.9, 0.8, 0.3, 1.};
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


    auto drawSemiCylinder = [](const double P[3], const double Q[3], double z0, double z1) {
        const double PI = 3.14159265358979323846;
        const int ARC_SEGMENTS = 24;

        double mx = (P[0] + Q[0]) * 0.5;
        double my = (P[1] + Q[1]) * 0.5;
        double dx = Q[0] - P[0];
        double dy = Q[1] - P[1];
        double len = std::sqrt(dx * dx + dy * dy);
        double r = len * 0.5;
        double ux = dx / len;
        double uy = dy / len;
        double nx = -uy;
        double ny = ux;

        // Нижнее полукруглое основание полуцилиндра
        glNormal3d(0.0, 0.0, -1.0);
        glBegin(GL_TRIANGLE_FAN);
        glColor3d(0.95, 0.95, 0.10);
        glVertex3d(mx, my, z0);
        for (int i = 0; i <= ARC_SEGMENTS; ++i) {
            double t = PI * i / ARC_SEGMENTS;
            double x = mx + r * std::cos(t) * ux + r * std::sin(t) * nx;
            double y = my + r * std::cos(t) * uy + r * std::sin(t) * ny;
            glVertex3d(x, y, z0);
        }
        glEnd();

        // Верхнее полукруглое основание полуцилиндра
        glNormal3d(0.0, 0.0, 1.0);
        glBegin(GL_TRIANGLE_FAN);
        glColor3d(0.00, 0.45, 0.00);
        glVertex3d(mx, my, z1);
        for (int i = 0; i <= ARC_SEGMENTS; ++i) {
            double t = PI * i / ARC_SEGMENTS;
            double x = mx + r * std::cos(t) * ux + r * std::sin(t) * nx;
            double y = my + r * std::cos(t) * uy + r * std::sin(t) * ny;
            glVertex3d(x, y, z1);
        }
        glEnd();

        // Боковая поверхность полуцилиндра
        glBegin(GL_QUADS);
        for (int i = 0; i < ARC_SEGMENTS; ++i) {
            double t1 = PI * i / ARC_SEGMENTS;
            double t2 = PI * (i + 1) / ARC_SEGMENTS;

            double x1 = mx + r * std::cos(t1) * ux + r * std::sin(t1) * nx;
            double y1 = my + r * std::cos(t1) * uy + r * std::sin(t1) * ny;
            double x2 = mx + r * std::cos(t2) * ux + r * std::sin(t2) * nx;
            double y2 = my + r * std::cos(t2) * uy + r * std::sin(t2) * ny;

            glColor3d(0.9 - 0.3 * i / ARC_SEGMENTS, 0.9, 0.1 + 0.4 * i / ARC_SEGMENTS);
            glVertex3d(x1, y1, z0);
            glVertex3d(x2, y2, z0);
            glVertex3d(x2, y2, z1);
            glVertex3d(x1, y1, z1);
        }
        glEnd();
        };


    auto setSideNormal = [](const double* v0, const double* v1) {
        double dx = v1[0] - v0[0];
        double dy = v1[1] - v0[1];
        double nx = -dy;
        double ny = dx;
        double len = std::sqrt(nx * nx + ny * ny);
        if (len > 0.0) {
            nx /= len;
            ny /= len;
        }
        glNormal3d(nx, ny, 0.0);
        };


    double A[]{ -4.0,  2.5, 0.0 };
    double B[]{ -0.5,  1.5, 0.0 };
    double C[]{ 0.5,  5.5, 0.0 };
    double D[]{ 1.5,  2.0, 0.0 };
    double E[]{ 5.0,  1.5, 0.0 };
    double F[]{ 3.0, -3.0, 0.0 };
    double G[]{ 0.0,  0.0, 0.0 };
    double H[]{ -3.5, -1.0, 0.0 };

    double A1[]{ -4.0,  2.5, 2.0 };
    double B1[]{ -0.5,  1.5, 2.0 };
    double C1[]{ 0.5,  5.5, 2.0 };
    double D1[]{ 1.5,  2.0, 2.0 };
    double E1[]{ 5.0,  1.5, 2.0 };
    double F1[]{ 3.0, -3.0, 2.0 };
    double G1[]{ 0.0,  0.0, 2.0 };
    double H1[]{ -3.5, -1.0, 2.0 };

    // --- ОТРИСОВКА КРЫШКИ И ДНА ПРИЗМЫ ---
    glBegin(GL_TRIANGLES);

    // Нижнее основание (дно) -> статическая нормаль (0, 0, -1)
    glNormal3d(0.0, 0.0, -1.0);
    glColor3d(1.0, 0.9, 0.7);   glVertex3dv(H);  glVertex3dv(A);  glVertex3dv(B);
    glColor3d(0.4, 0.7, 1.0);   glVertex3dv(H);  glVertex3dv(B);  glVertex3dv(G);
    glColor3d(1.0, 0.4, 0.4);   glVertex3dv(B);  glVertex3dv(C);  glVertex3dv(D);
    glColor3d(0.9, 0.0, 0.6);   glVertex3dv(B);  glVertex3dv(D);  glVertex3dv(G);
    glColor3d(0.0, 1.0, 0.6);   glVertex3dv(D);  glVertex3dv(E);  glVertex3dv(F);
    glColor3d(0.6, 1.0, 0.6);   glVertex3dv(D);  glVertex3dv(F);  glVertex3dv(G);

    // Верхнее основание (крышка) -> статическая нормаль (0, 0, 1)
    glNormal3d(0.0, 0.0, 1.0);
    glColor3d(0.85, 0.95, 1.0); glVertex3dv(H1); glVertex3dv(A1); glVertex3dv(B1);
    glColor3d(0.55, 0.75, 1.0); glVertex3dv(H1); glVertex3dv(B1); glVertex3dv(G1);
    glColor3d(1.0, 0.55, 0.55); glVertex3dv(B1); glVertex3dv(C1); glVertex3dv(D1);
    glColor3d(0.95, 0.2, 0.7);  glVertex3dv(B1); glVertex3dv(D1); glVertex3dv(G1);
    glColor3d(0.2, 1.0, 0.75);  glVertex3dv(D1); glVertex3dv(E1); glVertex3dv(F1);
    glColor3d(0.75, 1.0, 0.75); glVertex3dv(D1); glVertex3dv(F1); glVertex3dv(G1);

    glEnd();

    // --- ОТРИСОВКА БОКОВЫХ ПЛОСКИХ ГРАНЕЙ ПРИЗМЫ ---
    glBegin(GL_QUADS);

    setSideNormal(A, B);
    glColor3d(1.0, 0.6, 0.4);   glVertex3dv(A); glVertex3dv(B); glVertex3dv(B1); glVertex3dv(A1);

    setSideNormal(B, C);
    glColor3d(0.0, 0.7, 0.3);   glVertex3dv(B); glVertex3dv(C); glVertex3dv(C1); glVertex3dv(B1);

    setSideNormal(C, D);
    glColor3d(0.8, 0.0, 0.4);   glVertex3dv(C); glVertex3dv(D); glVertex3dv(D1); glVertex3dv(C1);

    setSideNormal(D, E);
    glColor3d(0.0, 0.3, 0.2);   glVertex3dv(D); glVertex3dv(E); glVertex3dv(E1); glVertex3dv(D1);

    setSideNormal(E, F);
    glColor3d(0.7, 0.6, 0.4);   glVertex3dv(E); glVertex3dv(F); glVertex3dv(F1); glVertex3dv(E1);

    setSideNormal(F, G);
    glColor3d(0.5, 0.0, 0.5);   glVertex3dv(F); glVertex3dv(G); glVertex3dv(G1); glVertex3dv(F1);

    setSideNormal(G, H);
    glColor3d(1.0, 0.5, 0.3);   glVertex3dv(G); glVertex3dv(H); glVertex3dv(H1); glVertex3dv(G1);

    glEnd();

    // --- ОТРИСОВКА ПОЛУЦИЛИНДРА НА СТОРОНЕ H-A ---
    const double PRISM_H = 2.0;
    drawSemiCylinder(H, A, 0.0, PRISM_H);

    //===============================================

    // Рисуем источник света
    light.DrawLightGizmo();

    //================Сообщение в верхнем левом углу=======================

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
       << L"delta_time: " << std::setprecision(5) << delta_time << std::endl;

    text.setPosition(10, gl.getHeight() - 10 - 180);
    text.setText(ss.str().c_str());
    text.Draw();

    // Восстанавливаем матрицу проекции на перспективу, которую сохраняли ранее.
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}
