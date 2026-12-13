/* gguf.c —— GGUF 头部与张量信息扫描（骨架：TODO 由你填） */
#define _POSIX_C_SOURCE 200809L

#include "gguf.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ---------- 小工具：按小端读定长整数 ----------
 * GGUF 全部是小端；这里自己拼，避免依赖主机字节序。
 */
static int read_u32(FILE *fp, uint32_t *v)
{
    unsigned char b[4];
    if (fread(b, 1, 4, fp) != 4) { return -1; }
    *v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return 0;
}

static int read_u64(FILE *fp, uint64_t *v)
{
    unsigned char b[8];
    int i = 0;
    uint64_t r = 0;
    if (fread(b, 1, 8, fp) != 8) { return -1; }
    for (i = 7; i >= 0; i--)
    {
        r = (r << 8) | (uint64_t)b[i];
    }
    *v = r;
    return 0;
}

/* ---------- 跳过 gguf_string ---------- */
static int skip_string(FILE *fp)
{
    uint64_t len = 0;
    if (read_u64(fp, &len) != 0) { return -1; }
    if (fseek(fp, (long)len, SEEK_CUR) != 0) { return -1; }
    return 0;
}

/* ---------- 跳过一个元数据值（递归处理数组） ----------
 * 类型编号（GGUF 规范）：
 *   0 uint8, 1 int8, 2 uint16, 3 int16, 4 uint32, 5 int32,
 *   6 float32, 7 bool, 8 string, 9 array, 10 uint64, 11 int64, 12 float64
 */
static int skip_value(FILE *fp, uint32_t type)
{
    switch (type)
    {
    case 0: /* uint8 */
    case 1: /* int8 */
    case 7: /* bool */
        return fseek(fp, 1, SEEK_CUR) == 0 ? 0 : -1;

    case 2: /* uint16 */
    case 3: /* int16 */
        return fseek(fp, 2, SEEK_CUR) == 0 ? 0 : -1;

    case 4: /* uint32 */
    case 5: /* int32 */
    case 6: /* float32 */
        return fseek(fp, 4, SEEK_CUR) == 0 ? 0 : -1;

    case 10: /* uint64 */
    case 11: /* int64 */
    case 12: /* float64 */
        return fseek(fp, 8, SEEK_CUR) == 0 ? 0 : -1;

    case 8: /* string */
        return skip_string(fp);

    case 9: /* array（数组） */
    {
        uint32_t elem_type = 0;
        uint64_t count = 0;
        uint64_t i = 0;
        
        /* 先读数组里每个元素的类型，再读元素个数 */
        if (read_u32(fp, &elem_type) != 0) return -1;
        if (read_u64(fp, &count) != 0) return -1;
        
        /* 循环跳过每一个元素 */
        for (i = 0; i < count; i++)
        {
            if (skip_value(fp, elem_type) != 0) return -1;
        }
        return 0;
    }

    default:
        return -1; /* 遇到未知类型，没法安全跳过 */
    }
}

int gguf_scan(const char *path, gguf_report *rep)
{
    FILE *fp = NULL;
    char magic[4];
    uint32_t ver = 0;
    uint64_t n_tensors = 0;
    uint64_t n_kv = 0;
    uint64_t i = 0;

    if (path == NULL || rep == NULL)
    {
        return -1;
    }
    (void)memset(rep, 0, sizeof(*rep));

    fp = fopen(path, "rb");
    if (fp == NULL)
    {
        LOGW("gguf_scan: 打不开 %s", path);
        return -1;
    }

    if (fread(magic, 1, 4, fp) != 4 || memcmp(magic, "GGUF", 4) != 0)
    {
        LOGW("gguf_scan: 魔数不是 GGUF");
        (void)fclose(fp);
        return -1;
    }
    if (read_u32(fp, &ver) != 0)
    {
        (void)fclose(fp);
        return -1;
    }
    if (ver < 2 || ver > 3)
    {
        LOGW("gguf_scan: 不支持的版本 %u", ver);
        (void)fclose(fp);
        return -1;
    }
    rep->version = ver;

    if (read_u64(fp, &n_tensors) != 0 || read_u64(fp, &n_kv) != 0)
    {
        (void)fclose(fp);
        return -1;
    }
    rep->n_tensors = (long long)n_tensors;
    rep->n_kv = (long long)n_kv;

    /* ① 跳过全部元数据 KV */
    for (i = 0; i < n_kv; i++)
    {
        uint32_t vtype = 0;
        if (skip_string(fp) != 0) { (void)fclose(fp); return -1; }
        if (read_u32(fp, &vtype) != 0) { (void)fclose(fp); return -1; }
        if (skip_value(fp, vtype) != 0)
        {
            LOGW("gguf_scan: 跳过元数据失败（第 %llu 项，类型 %u）",
                 (unsigned long long)i, vtype);
            (void)fclose(fp);
            return -1;
        }
    }

    /* ② 逐个张量信息，按类型聚合 */
    for (i = 0; i < n_tensors; i++)
    {
        uint32_t n_dims = 0;
        uint32_t ttype = 0;
        uint64_t offset = 0;
        double elems = 1.0;
        uint64_t d = 0;
        uint32_t k = 0;

        if (skip_string(fp) != 0) { (void)fclose(fp); return -1; }
        if (read_u32(fp, &n_dims) != 0) { (void)fclose(fp); return -1; }
        if (n_dims == 0 || n_dims > 8)
        {
            LOGW("gguf_scan: 维度数异常 %u", n_dims);
            (void)fclose(fp);
            return -1;
        }
        for (d = 0; d < n_dims; d++)
        {
            uint64_t dim = 0;
            if (read_u64(fp, &dim) != 0) { (void)fclose(fp); return -1; }
            elems *= (double)dim;
        }
        if (read_u32(fp, &ttype) != 0) { (void)fclose(fp); return -1; }
        if (read_u64(fp, &offset) != 0) { (void)fclose(fp); return -1; }
        (void)offset;

        /* 找到或新建该类型的统计项 */
        for (k = 0; k < (uint32_t)rep->n_type_kinds; k++)
        {
            if (rep->kinds[k].type_id == (int)ttype) { break; }
        }
        if (k == (uint32_t)rep->n_type_kinds)
        {
            if (rep->n_type_kinds >= GGUF_MAX_TYPES)
            {
                LOGW("gguf_scan: 类型种类超过上限");
                (void)fclose(fp);
                return -1;
            }
            rep->kinds[k].type_id = (int)ttype;
            rep->kinds[k].n_tensors = 0;
            rep->kinds[k].n_elements = 0.0;
            rep->kinds[k].bytes = 0.0;
            rep->n_type_kinds++;
        }

        rep->kinds[k].n_tensors++;
        rep->kinds[k].n_elements += elems;
        rep->kinds[k].bytes += elems * gguf_bits_per_weight((int)ttype) / 8.0;
        rep->total_elements += elems;
        rep->total_bytes += elems * gguf_bits_per_weight((int)ttype) / 8.0;
    }

    (void)fclose(fp);
    return 0;
}

const char *gguf_type_name(int type_id)
{
    switch (type_id)
    {
    case 0:  return "F32";
    case 1:  return "F16";
    case 2:  return "Q4_0";
    case 3:  return "Q4_1";
    case 6:  return "Q5_0";
    case 7:  return "Q5_1";
    case 8:  return "Q8_0";
    case 10: return "Q2_K";
    case 11: return "Q3_K";
    case 12: return "Q4_K";
    case 13: return "Q5_K";
    case 14: return "Q6_K";
    case 15: return "Q8_K";
    case 30: return "BF16";
    default: return "UNKNOWN";
    }
}

double gguf_bits_per_weight(int type_id)
{
    switch (type_id)
    {
    case 0:  return 32.0;     /* F32 */
    case 1:  return 16.0;     /* F16 */
    case 30: return 16.0;     /* BF16 */

    case 2:  return 4.5;      /* Q4_0 */
    case 3:  return 5.0;      /* Q4_1 */
    case 6:  return 5.5;      /* Q5_0 */
    case 7:  return 6.0;      /* Q5_1 */
    case 8:  return 8.5;      /* Q8_0 */

    case 10: return 2.5625;   /* Q2_K */
    case 11: return 3.4375;   /* Q3_K */
    case 12: return 4.5;      /* Q4_K */
    case 13: return 5.5;      /* Q5_K */
    case 14: return 6.5625;   /* Q6_K */
    case 15: return 8.5;      /* Q8_K */

    default: return 0.0;
    }
}
