/*
 * Regression checks for the extended read API:
 *   mitab_c_get_bounds, mitab_c_get_extent, mitab_c_get_feature_extent,
 *   mitab_c_read_feature_ref, mitab_c_next_feature_ref.
 *
 * The program loads mitab.dll and does not require a project change.
 * From a VS2013 x86 prompt, at the repository root:
 *
 *   cl /nologo /W3 /EHsc /MT tests\extended_read_api.cpp /Feextended_read_api.exe
 *   extended_read_api.exe bin\Win32\Release\mitab.dll %TEMP%\mitab-extended-read
 *
 * Exit 0 means every check passed. The work directory is created if needed.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

typedef void *mitab_handle;
typedef void *mitab_feature;

#define TABFC_NoGeom 0
#define TABFC_Point 1
#define TABFC_Polyline 5
#define TABFC_Region 7
#define TABFT_Char 1

static int g_fail = 0;

static void check(int cond, const char *msg)
{
    if (!cond)
    {
        printf("FAIL %s\n", msg);
        g_fail++;
    }
    else
        printf("OK   %s\n", msg);
}

#define LOAD(name, bytes, T) \
    T name = (T)GetProcAddress(dll, "_" #name "@" #bytes); \
    if (name == NULL) { printf("FAIL missing _" #name "@" #bytes "\n"); return 2; }

typedef mitab_handle (__stdcall *t_create)(const char *, const char *, const char *, double, double, double, double);
typedef void (__stdcall *t_close)(mitab_handle);
typedef mitab_handle (__stdcall *t_open)(const char *);
typedef int (__stdcall *t_set_charset)(mitab_handle, const char *);
typedef int (__stdcall *t_add_field)(mitab_handle, const char *, int, int, int, int, int);
typedef mitab_feature (__stdcall *t_create_feature)(mitab_handle, int);
typedef void (__stdcall *t_set_points)(mitab_feature, int, int, double *, double *);
typedef void (__stdcall *t_set_field)(mitab_feature, int, const char *);
typedef int (__stdcall *t_write_feature)(mitab_handle, mitab_feature);
typedef void (__stdcall *t_destroy_feature)(mitab_feature);
typedef int (__stdcall *t_get_bounds)(mitab_handle, double *, double *, double *, double *);
typedef int (__stdcall *t_get_extent)(mitab_handle, double *, double *, double *, double *);
typedef int (__stdcall *t_get_feature_extent)(mitab_feature, double *, double *, double *, double *);
typedef int (__stdcall *t_get_feature_count)(mitab_handle);
typedef int (__stdcall *t_next_feature_id)(mitab_handle, int);
typedef mitab_feature (__stdcall *t_read_feature)(mitab_handle, int);
typedef mitab_feature (__stdcall *t_read_feature_ref)(mitab_handle, int);
typedef mitab_feature (__stdcall *t_next_feature_ref)(mitab_handle, int *);
typedef int (__stdcall *t_get_type)(mitab_feature);
typedef int (__stdcall *t_get_parts)(mitab_feature);
typedef int (__stdcall *t_get_vertex_count)(mitab_feature, int);
typedef double (__stdcall *t_get_vertex_x)(mitab_feature, int, int);
typedef double (__stdcall *t_get_vertex_y)(mitab_feature, int, int);
typedef const char * (__stdcall *t_get_field_as_string)(mitab_feature, int);
typedef const char * (__stdcall *t_get_field_name)(mitab_handle, int);
typedef const char * (__stdcall *t_getlasterrormsg)(void);

static int near_eq(double a, double b)
{
    return fabs(a - b) < 1e-4;
}

static int envelope_near(double xmin, double ymin, double xmax, double ymax,
                         double x0, double y0, double x1, double y1)
{
    return near_eq(xmin, x0) && near_eq(ymin, y0) && near_eq(xmax, x1) && near_eq(ymax, y1);
}

static void ring(t_set_points set_points, mitab_feature f, int part,
                 double x0, double y0, double x1, double y1)
{
    double x[5], y[5];
    x[0] = x0; x[1] = x1; x[2] = x1; x[3] = x0; x[4] = x0;
    y[0] = y0; y[1] = y0; y[2] = y1; y[3] = y1; y[4] = y0;
    set_points(f, part, 5, x, y);
}

static void unchanged(double xmin, double ymin, double xmax, double ymax, const char *msg)
{
    check(xmin == 1234567.0 && ymin == 1234567.0 && xmax == 1234567.0 && ymax == 1234567.0, msg);
}

int main(int argc, char **argv)
{
    HMODULE dll;
    char tab_path[MAX_PATH], mif_path[MAX_PATH];
    const char *field_name = "\xC8\xEC\xFF_\xA8";
    const char *field_value = "\xD2\xEE\xF7\xEA\xE0 \xA8\xB8";
    mitab_handle h;
    mitab_feature f;
    double xmin, ymin, xmax, ymax;
    double px = 1.25, py = 2.5;
    double lx[2], ly[2];
    int fid, count, id;
    char owned_value[80];
    char ref_value[80];

    if (argc != 3)
    {
        printf("usage: extread <mitab.dll> <workdir>\n");
        return 2;
    }
    dll = LoadLibraryA(argv[1]);
    if (dll == NULL)
    {
        printf("FAIL LoadLibrary %lu\n", GetLastError());
        return 2;
    }

    LOAD(mitab_c_create, 44, t_create);
    LOAD(mitab_c_close, 4, t_close);
    LOAD(mitab_c_open, 4, t_open);
    LOAD(mitab_c_set_charset, 8, t_set_charset);
    LOAD(mitab_c_add_field, 28, t_add_field);
    LOAD(mitab_c_create_feature, 8, t_create_feature);
    LOAD(mitab_c_set_points, 20, t_set_points);
    LOAD(mitab_c_set_field, 12, t_set_field);
    LOAD(mitab_c_write_feature, 8, t_write_feature);
    LOAD(mitab_c_destroy_feature, 4, t_destroy_feature);
    LOAD(mitab_c_get_bounds, 20, t_get_bounds);
    LOAD(mitab_c_get_extent, 20, t_get_extent);
    LOAD(mitab_c_get_feature_extent, 20, t_get_feature_extent);
    LOAD(mitab_c_get_feature_count, 4, t_get_feature_count);
    LOAD(mitab_c_next_feature_id, 8, t_next_feature_id);
    LOAD(mitab_c_read_feature, 8, t_read_feature);
    LOAD(mitab_c_read_feature_ref, 8, t_read_feature_ref);
    LOAD(mitab_c_next_feature_ref, 8, t_next_feature_ref);
    LOAD(mitab_c_get_type, 4, t_get_type);
    LOAD(mitab_c_get_parts, 4, t_get_parts);
    LOAD(mitab_c_get_vertex_count, 8, t_get_vertex_count);
    LOAD(mitab_c_get_vertex_x, 12, t_get_vertex_x);
    LOAD(mitab_c_get_vertex_y, 12, t_get_vertex_y);
    LOAD(mitab_c_get_field_as_string, 8, t_get_field_as_string);
    LOAD(mitab_c_get_field_name, 8, t_get_field_name);
    LOAD(mitab_c_getlasterrormsg, 0, t_getlasterrormsg);

    CreateDirectoryA(argv[2], NULL);
    _snprintf_s(tab_path, MAX_PATH, _TRUNCATE, "%s\\sample.tab", argv[2]);
    _snprintf_s(mif_path, MAX_PATH, _TRUNCATE, "%s\\sample.mif", argv[2]);

    h = mitab_c_create(tab_path, "tab", "Earth Projection 1, 104", 100, -100, 100, -100);
    check(h != NULL, "create tab");
    if (h == NULL)
        return 1;
    check(mitab_c_set_charset(h, "WindowsCyrillic") == 0, "charset");
    check(mitab_c_add_field(h, field_name, TABFT_Char, 40, 0, 0, 0) == 0, "add cp1251 field");

    f = mitab_c_create_feature(h, TABFC_Point);
    mitab_c_set_points(f, 0, 1, &px, &py);
    mitab_c_set_field(f, 0, field_value);
    check(mitab_c_write_feature(h, f) == 1, "write point");
    mitab_c_destroy_feature(f);

    lx[0] = 0; lx[1] = 8; ly[0] = 0; ly[1] = 4;
    f = mitab_c_create_feature(h, TABFC_Polyline);
    mitab_c_set_points(f, 0, 2, lx, ly);
    mitab_c_set_field(f, 0, "line");
    check(mitab_c_write_feature(h, f) == 1, "write line");
    mitab_c_destroy_feature(f);

    f = mitab_c_create_feature(h, TABFC_Region);
    ring(mitab_c_set_points, f, 0, 0, 0, 10, 10);
    mitab_c_set_field(f, 0, "polygon");
    check(mitab_c_write_feature(h, f) == 1, "write polygon");
    mitab_c_destroy_feature(f);

    f = mitab_c_create_feature(h, TABFC_Region);
    ring(mitab_c_set_points, f, 0, 0, 0, 5, 5);
    ring(mitab_c_set_points, f, 0, 20, 20, 30, 30);
    mitab_c_set_field(f, 0, "multipolygon");
    check(mitab_c_get_parts(f) == 2, "multipolygon parts before write");
    check(mitab_c_write_feature(h, f) == 1, "write multipolygon");
    mitab_c_destroy_feature(f);

    f = mitab_c_create_feature(h, TABFC_NoGeom);
    mitab_c_set_field(f, 0, "empty");
    xmin = ymin = xmax = ymax = 1234567.0;
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == -1, "empty geometry extent");
    unchanged(xmin, ymin, xmax, ymax, "empty geometry leaves outputs");
    check(mitab_c_write_feature(h, f) == 1, "write empty");
    mitab_c_destroy_feature(f);
    mitab_c_close(h);

    h = mitab_c_open(tab_path);
    check(h != NULL, "open tab");
    check(strcmp(mitab_c_get_field_name(h, 0), field_name) == 0, "cp1251 field name round-trip");

    xmin = ymin = xmax = ymax = 0;
    check(mitab_c_get_bounds(h, &xmin, &ymin, &xmax, &ymax) == 0, "tab bounds");
    check(xmin <= -99.99 && ymin <= -99.99 && xmax >= 99.99 && ymax >= 99.99, "tab storage bounds");
    printf("     tab bounds %g %g %g %g\n", xmin, ymin, xmax, ymax);

    xmin = ymin = xmax = ymax = 0;
    check(mitab_c_get_extent(h, &xmin, &ymin, &xmax, &ymax) == 0, "tab extent");
    check(xmin >= -1 && ymin >= -1 && xmax >= 29.99 && ymax >= 29.99 && xmax < 50 && ymax < 50, "tab data extent");
    printf("     tab extent %g %g %g %g\n", xmin, ymin, xmax, ymax);

    fid = mitab_c_next_feature_id(h, -1);
    f = mitab_c_read_feature(h, fid);
    check(mitab_c_get_type(f) == TABFC_Point, "point type");
    xmin = ymin = xmax = ymax = 0;
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == 0, "point mbr");
    check(envelope_near(xmin, ymin, xmax, ymax, px, py, px, py), "point envelope");
    check(strcmp(mitab_c_get_field_as_string(f, 0), field_value) == 0, "cp1251 value Yo/yo");
    mitab_c_destroy_feature(f);

    fid = mitab_c_next_feature_id(h, fid);
    f = mitab_c_read_feature(h, fid);
    check(mitab_c_get_type(f) == TABFC_Polyline, "line type");
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == 0, "line mbr");
    check(envelope_near(xmin, ymin, xmax, ymax, 0, 0, 8, 4), "line envelope");
    mitab_c_destroy_feature(f);

    fid = mitab_c_next_feature_id(h, fid);
    f = mitab_c_read_feature(h, fid);
    check(mitab_c_get_type(f) == TABFC_Region, "polygon type");
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == 0, "polygon mbr");
    check(envelope_near(xmin, ymin, xmax, ymax, 0, 0, 10, 10), "polygon envelope");
    mitab_c_destroy_feature(f);

    fid = mitab_c_next_feature_id(h, fid);
    f = mitab_c_read_feature(h, fid);
    check(mitab_c_get_type(f) == TABFC_Region, "multipolygon type");
    check(mitab_c_get_parts(f) == 2, "multipolygon parts after read");
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == 0, "multipolygon mbr");
    check(envelope_near(xmin, ymin, xmax, ymax, 0, 0, 30, 30), "multipolygon envelope");
    mitab_c_destroy_feature(f);

    fid = mitab_c_next_feature_id(h, fid);
    f = mitab_c_read_feature(h, fid);
    check(mitab_c_get_type(f) == TABFC_NoGeom, "empty type after read");
    xmin = ymin = xmax = ymax = 1234567.0;
    check(mitab_c_get_feature_extent(f, &xmin, &ymin, &xmax, &ymax) == -1, "empty extent after read");
    unchanged(xmin, ymin, xmax, ymax, "empty read leaves outputs");
    mitab_c_destroy_feature(f);
    mitab_c_close(h);

    h = mitab_c_open(tab_path);
    count = 0;
    for (id = mitab_c_next_feature_id(h, -1); id > 0; id = mitab_c_next_feature_id(h, id))
    {
        mitab_feature owned = mitab_c_read_feature(h, id);
        mitab_feature ref = mitab_c_read_feature_ref(h, id);
        int part, vertex, parts;
        check(owned != NULL && ref != NULL && owned != ref, "owned clone differs from ref");
        check(mitab_c_get_type(owned) == mitab_c_get_type(ref), "ref type matches");
        strncpy_s(owned_value, sizeof(owned_value), mitab_c_get_field_as_string(owned, 0), _TRUNCATE);
        strncpy_s(ref_value, sizeof(ref_value), mitab_c_get_field_as_string(ref, 0), _TRUNCATE);
        check(strcmp(owned_value, ref_value) == 0, "ref attribute matches");
        parts = mitab_c_get_parts(owned);
        check(parts == mitab_c_get_parts(ref), "ref part count matches");
        for (part = 0; part < parts; part++)
        {
            int nv = mitab_c_get_vertex_count(owned, part);
            check(nv == mitab_c_get_vertex_count(ref, part), "ref vertex count matches");
            for (vertex = 0; vertex < nv; vertex++)
            {
                check(near_eq(mitab_c_get_vertex_x(owned, part, vertex),
                              mitab_c_get_vertex_x(ref, part, vertex)) &&
                      near_eq(mitab_c_get_vertex_y(owned, part, vertex),
                              mitab_c_get_vertex_y(ref, part, vertex)),
                      "ref vertex matches");
            }
        }
        mitab_c_destroy_feature(owned);
        count++;
    }
    check(count == 5, "compared all five features");
    mitab_c_close(h);

    h = mitab_c_open(tab_path);
    fid = -1;
    count = 0;
    while ((f = mitab_c_next_feature_ref(h, &fid)) != NULL)
    {
        check(fid > 0, "sequential ref id");
        check(mitab_c_get_field_as_string(f, 0) != NULL, "sequential ref field");
        count++;
    }
    check(count == mitab_c_get_feature_count(h), "sequential ref covers the table");
    check(fid == -1, "sequential ref ends at -1");
    mitab_c_close(h);

    xmin = ymin = xmax = ymax = 1234567.0;
    check(mitab_c_get_bounds(NULL, &xmin, &ymin, &xmax, &ymax) == -1, "bounds null handle");
    unchanged(xmin, ymin, xmax, ymax, "bounds null handle leaves outputs");
    h = mitab_c_open(tab_path);
    check(mitab_c_get_bounds(h, NULL, &ymin, &xmax, &ymax) == -1, "bounds null xmin");
    check(ymin == 1234567.0 && xmax == 1234567.0 && ymax == 1234567.0, "bounds null xmin leaves other outputs");
    check(mitab_c_get_extent(h, &xmin, &ymin, &xmax, NULL) == -1, "extent null ymax");
    check(xmin == 1234567.0, "extent null ymax leaves xmin");
    check(mitab_c_get_feature_extent(NULL, &xmin, &ymin, &xmax, &ymax) == -1, "feature extent null");
    unchanged(xmin, ymin, xmax, ymax, "feature extent null leaves outputs");
    check(mitab_c_read_feature_ref(NULL, 1) == NULL, "ref null handle");
    check(mitab_c_read_feature_ref(h, -1) == NULL, "ref negative id");
    fid = 7;
    check(mitab_c_next_feature_ref(NULL, &fid) == NULL && fid == 7, "next ref null handle keeps fid");
    check(mitab_c_next_feature_ref(h, NULL) == NULL, "next ref null fid");
    mitab_c_close(h);

    h = mitab_c_create(mif_path, "mif", "Earth Projection 1, 104", 100, -100, 100, -100);
    check(h != NULL, "create mif");
    check(mitab_c_set_charset(h, "WindowsCyrillic") == 0, "mif charset");
    check(mitab_c_add_field(h, field_name, TABFT_Char, 40, 0, 0, 0) == 0, "mif field");
    f = mitab_c_create_feature(h, TABFC_Point);
    mitab_c_set_points(f, 0, 1, &px, &py);
    mitab_c_set_field(f, 0, field_value);
    check(mitab_c_write_feature(h, f) == 1, "write mif point");
    mitab_c_destroy_feature(f);
    f = mitab_c_create_feature(h, TABFC_Region);
    ring(mitab_c_set_points, f, 0, 0, 0, 30, 30);
    mitab_c_set_field(f, 0, "box");
    check(mitab_c_write_feature(h, f) == 1, "write mif region");
    mitab_c_destroy_feature(f);
    mitab_c_close(h);

    h = mitab_c_open(mif_path);
    check(h != NULL, "open mif");
    xmin = ymin = xmax = ymax = 1234567.0;
    check(mitab_c_get_extent(h, &xmin, &ymin, &xmax, &ymax) == -1, "mif extent before preparse");
    unchanged(xmin, ymin, xmax, ymax, "mif extent before preparse leaves outputs");
    check(mitab_c_get_feature_count(h) == 2, "mif feature count preparses");
    check(mitab_c_get_extent(h, &xmin, &ymin, &xmax, &ymax) == 0, "mif extent after preparse");
    check(xmin <= 1.25 && ymin <= 2.5 && xmax >= 29.99 && ymax >= 29.99, "mif data extent");
    printf("     mif extent %g %g %g %g\n", xmin, ymin, xmax, ymax);
    check(strcmp(mitab_c_get_field_name(h, 0), field_name) == 0, "mif cp1251 field name");
    fid = mitab_c_next_feature_id(h, -1);
    f = mitab_c_read_feature_ref(h, fid);
    check(f != NULL && strcmp(mitab_c_get_field_as_string(f, 0), field_value) == 0, "mif cp1251 ref value");
    mitab_c_close(h);

    printf(g_fail ? "FAILED %d\n" : "ALL PASSED\n", g_fail);
    return g_fail ? 1 : 0;
}
