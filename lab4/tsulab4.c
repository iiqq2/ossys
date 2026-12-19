#define pr_fmt(fmt) "tsulab4: " fmt

#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/random.h>
#include <linux/seq_file.h>
#include <linux/workqueue.h>

enum { JOB_COUNT = 5, MAX_ACTIVE = 2 };

struct lab_job {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
	unsigned int stage_ms;
	unsigned int completed;
};

static struct lab_job jobs[JOB_COUNT];
static struct workqueue_struct *queue;
static struct proc_dir_entry *status_entry;

static void run_job(struct work_struct *work)
{
	struct lab_job *job = container_of(work, struct lab_job, work);
	unsigned int stage;

	for (stage = 1; stage <= job->stages; ++stage) {
		pr_info("job %u stage %u/%u (%u ms)\n",
			job->id, stage, job->stages, job->stage_ms);
		msleep(job->stage_ms);
		WRITE_ONCE(job->completed, stage);
	}
	pr_info("job %u finished\n", job->id);
}

static int show_status(struct seq_file *seq, void *unused)
{
	unsigned int i;

	for (i = 0; i < JOB_COUNT; ++i)
		seq_printf(seq, "job %u completed %u/%u\n", jobs[i].id,
			   READ_ONCE(jobs[i].completed), jobs[i].stages);
	return 0;
}

static int __init tsulab4_init(void)
{
	unsigned int i;

	queue = alloc_workqueue("tsulab4_queue", WQ_UNBOUND, MAX_ACTIVE);
	if (!queue)
		return -ENOMEM;

	for (i = 0; i < JOB_COUNT; ++i) {
		struct lab_job *job = &jobs[i];

		job->id = i + 1;
		job->stages = 2 + get_random_u32_below(3);
		job->stage_ms = 1000 + get_random_u32_below(501);
		INIT_WORK(&job->work, run_job);
	}

	status_entry = proc_create_single("tsulab4", 0444, NULL, show_status);
	if (!status_entry) {
		destroy_workqueue(queue);
		return -ENOMEM;
	}

	for (i = 0; i < JOB_COUNT; ++i)
		queue_work(queue, &jobs[i].work);
	return 0;
}

static void __exit tsulab4_exit(void)
{
	proc_remove(status_entry);
	flush_workqueue(queue);
	destroy_workqueue(queue);
	pr_info("all %u jobs finished, queue destroyed\n", (unsigned int)JOB_COUNT);
}

module_init(tsulab4_init);
module_exit(tsulab4_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Staged background jobs on a private workqueue");
