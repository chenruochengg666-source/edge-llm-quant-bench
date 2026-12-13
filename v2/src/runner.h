/* runner.h —— 子进程执行（M3c）
 *
 * 为什么单独一个模块：conductor 只管"什么时候跑哪个档位"，
 * 至于"怎么把命令跑起来、怎么收输出、超时怎么办"，全在这里。
 *
 * 设计原则（三条，都来自论文一的教训）：
 *   ① **不用 system()**：它经 shell 解释，参数里有空格/引号就会出错；
 *      一律用 execvp + 参数数组，参数不做二次解释。
 *   ② **超时必须能杀**：LLM 评测偶发卡死（等待输入、死锁），
 *      没有超时机制会挂住整批任务。
 *   ③ **stdout/stderr 分开落盘**：结果走 stdout 文件，告警走 stderr 文件，
 *      与项目一贯的 stdout/stderr 纪律一致。
 */
#ifndef V2_RUNNER_H
#define V2_RUNNER_H

/* 执行结果 */
typedef struct {
    int  exit_code;    /* 子进程退出码；-1 表示未正常退出（被信号终止/超时） */
    int  timed_out;    /* 1 = 超时被我方杀掉 */
    long elapsed_ms;   /* 实际耗时 */
} runner_result;

/* 执行一个命令。
 *   argv        以 NULL 结尾的参数数组（argv[0] 为程序名）
 *   out_path    子进程 stdout 重定向到的文件；NULL 表示丢弃
 *   err_path    子进程 stderr 重定向到的文件；NULL 表示丢弃
 *   timeout_ms  超时（毫秒）；<=0 表示不设超时
 *   res         结果输出，可为 NULL
 *
 * 返回：0 正常结束（不论退出码是多少，见 res->exit_code）；
 *      -1 参数错误或创建子进程失败。
 */
int runner_exec(const char *const argv[], const char *out_path,
                const char *err_path, int timeout_ms, runner_result *res);

#endif /* V2_RUNNER_H */
