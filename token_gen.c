/*This project is for visualizing token generation as models run, like ollama models, to check for speed and to fine tune my system for peak stable performance*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <cjson/cJSON.h>
#include <time.h>

typedef struct {
    double last_token_time;
    long long token_count;
    double start_time;
    FILE *out;
} StreamContext;

static void stream_ctx_init(StreamContext *ctx) {
    ctx->last_token_time = 0;
    ctx->token_count = 0;
    ctx->start_time = 0;
    ctx->out = stdout;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// Simple line buffer (reuse previous implementation but I'll inline for brevity)
typedef struct {
    char *data;
    size_t size, cap;
} SimpleBuffer;


static void sb_init(SimpleBuffer *sb) {
    sb->cap = 1024;
    sb->data = malloc(sb->cap);
    sb->size = 0;
    if (sb->data) sb->data[0] = '\0';
}

static void sb_append(SimpleBuffer *sb, const char *str, size_t len) {
    if (sb->size + len + 1 > sb->cap) {
        sb->cap = (sb->size + len + 1) * 2;
        sb->data = realloc(sb->data, sb->cap);
    }
    memcpy(sb->data + sb->size, str, len);
    sb->size += len;
    sb->data[sb->size] = '\0';
}

static void sb_clear(SimpleBuffer *sb) {
    sb->size = 0;
    if (sb->data) sb->data[0] = '\0';
}

static size_t write_callback_live(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    StreamContext *ctx = (StreamContext *)userp;
    static SimpleBuffer line_buf;
    static int initialized = 0;
    if (!initialized) {
        sb_init(&line_buf);
        initialized = 1;
    }
    const char *data = (const char *)contents;
    size_t start = 0;
    for (size_t i = 0; i < realsize; i++) {
        if (data[i] == '\n') {
            size_t line_len = i - start;
            sb_append(&line_buf, data + start, line_len);
            if (line_buf.size > 0) {
                cJSON *root = cJSON_Parse(line_buf.data);
                if (root) {
                    cJSON *err = cJSON_GetObjectItem(root, "error");
                    if (err && cJSON_IsString(err)) {
                        fprintf(stderr, "\nOllama API Error: %s\n", err->valuestring);
                    }

                    cJSON *token = cJSON_GetObjectItem(root, "response");
                    cJSON *done = cJSON_GetObjectItem(root, "done");
                    if (token && cJSON_IsString(token)) {
                        double now = now_sec();
                        ctx->token_count++;
                        fprintf(ctx->out, "%s", token->valuestring);
                        if (ctx->last_token_time > 0) {
                            double delta = now - ctx->last_token_time;
                            if (delta > 0) {
                                double instant_tps = 1.0 / delta;
                                fprintf(ctx->out, " \033[90m[%.1f tok/s]\033[0m", instant_tps);
                            }
                        } else {
                            // first token: just note the time
                        }
                        ctx->last_token_time = now;
                        fflush(ctx->out);
                    }
                    if (done && cJSON_IsTrue(done)) {
                        cJSON *eval_count = cJSON_GetObjectItem(root, "eval_count");
                        cJSON *eval_duration = cJSON_GetObjectItem(root, "eval_duration");
                        cJSON *prompt_eval_count = cJSON_GetObjectItem(root, "prompt_eval_count");
                        
                        if (eval_count && eval_duration) {
                            long long total_tokens = eval_count->valueint;
                            long long dur_ns = eval_duration->valuedouble;
                            double total_sec = dur_ns / 1e9;
                            double avg_tps = total_tokens / total_sec;
                            
                            long long p_tokens = prompt_eval_count ? prompt_eval_count->valueint : 0;
                            long long total_all = total_tokens + p_tokens;

                            fprintf(ctx->out, "\n\n📊 Final: %lld tokens in %.2f sec = %.2f tok/s (avg)\n",
                            total_tokens, total_sec, avg_tps);

                            // Save to token_gen_log.txt
                            FILE *log_file = fopen("token_gen_log.txt", "a+");
                            if (log_file) {
                                // Get current timestamp
                                time_t now_time = time(NULL);
                                struct tm *t = localtime(&now_time);
                                char time_str[32];
                                strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", t);

                                // Check if file is empty to write header
                                fseek(log_file, 0, SEEK_END);
                                if (ftell(log_file) == 0) {
                                    fprintf(log_file, "Timestamp,Model,Total_Tokens,Prompt_Tokens,Eval_Tokens,Total_Time_Sec,Tokens_Per_Sec\n");
                                }
                                
                                cJSON *model_str = cJSON_GetObjectItem(root, "model");
                                const char *model_name = (model_str && cJSON_IsString(model_str)) ? model_str->valuestring : "unknown";

                                fprintf(log_file, "%s,%s,%lld,%lld,%lld,%.3f,%.2f\n",
                                        time_str, model_name, total_all, p_tokens, total_tokens, total_sec, avg_tps);
                                fprintf(log_file, "[%s] Model: %s | Final: %lld tokens in %.2f sec = %.2f tok/s (avg)\n",
                                        time_str, model_name, total_tokens, total_sec, avg_tps);
                                fclose(log_file);
                            }
                        }
                    }
                    cJSON_Delete(root);
                }
            }
            sb_clear(&line_buf);
            start = i + 1;
        }
    }
    if (start < realsize) {
        sb_append(&line_buf, data + start, realsize - start);
    }
    return realsize;
}

int main(int argc, char *argv[]) {
    char prompt_buffer[2048];
    const char *prompt = NULL;

    if (argc > 1) {
        prompt = argv[1];
    } else {
        printf("\nEnter your prompt for the model: ");
        if (fgets(prompt_buffer, sizeof(prompt_buffer), stdin) != NULL) {
            // Remove trailing newline if present
            prompt_buffer[strcspn(prompt_buffer, "\n")] = '\0';
            prompt = prompt_buffer;
        } else {
            prompt = "List three colors of the rainbow.";
        }
    }

    const char *model = "phi3:mini"; // Change this to your desired model name

    CURL *curl;
    CURLcode res;
    StreamContext ctx;
    stream_ctx_init(&ctx);
    ctx.start_time = now_sec();
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "model", model);
    cJSON_AddStringToObject(json, "prompt", prompt);
    cJSON_AddTrueToObject(json, "stream");
    char *json_string = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    if (curl) {
        struct curl_slist *headers = NULL;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_URL, "http://localhost:11434/api/generate");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_string);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback_live);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);

        printf("💨 Streaming with live token rate:\n\n");
        res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            fprintf(stderr, "\ncurl error: %s\n", curl_easy_strerror(res));
        }
        
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
    }
    free(json_string);
    curl_global_cleanup();
    return 0;
}

