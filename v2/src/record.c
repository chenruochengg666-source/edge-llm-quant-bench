/* record.c —— Record 的校验规则 */
#include "record.h"
#include <string.h>

int record_is_valid(const Record *r)
{
    if (r == NULL)
    {
        return 0;
    }
    /* 必需字段不得为空；item_id 允许为 0（题号从 0 开始也合理），
       但 score 必须在 [0,1] 内。 */
    if (r->model_id[0] == '\0' || r->quant_level[0] == '\0')
    {
        return 0;
    }
    if (r->prediction[0] == '\0' || r->ground_truth[0] == '\0')
    {
        return 0;
    }
    if (r->score < 0.0 || r->score > 1.0)
    {
        return 0;
    }
    return 1;
}
