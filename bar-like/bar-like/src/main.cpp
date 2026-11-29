/*entry point of the game*/

// roughly:
co::task_t co_main() {
    /* whatever init here ... */

    /* all high level are from lua */
    ASSERT_ECOFN(co_await lua_main());
    co_return 0;
}
int main(int argc, char const *argv[])
{
    pool = co::create_pool();
    /* whatever else needs sched */
    pool->sched(co_main());
    return pool->run();
}

/* btw we use vulkan from utils */