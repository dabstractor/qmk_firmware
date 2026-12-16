-- open this file in nvim and run: `:trust "%:p"`

local root = vim.fn.fnamemodify(debug.getinfo(1, "S").source:sub(2), ":p:h")
local flash_job = nil

vim.api.nvim_create_user_command("Flash", function()
    if flash_job then
        vim.notify("Flash already running...", vim.log.levels.WARN)
        return
    end

    local frames = { "⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏" }
    local i = 1
    local timer = vim.uv.new_timer()

    timer:start(
        0,
        100,
        vim.schedule_wrap(function()
            if not flash_job then
                return
            end
            vim.api.nvim_echo({ { frames[i] .. " Flashing QMK firmware...", "Comment" } }, false, {})
            i = (i % #frames) + 1
        end)
    )

    flash_job = vim.system(
        { "./flash" },
        { cwd = root, text = true },
        vim.schedule_wrap(function(obj)
            flash_job = nil
            timer:stop()
            timer:close()
            vim.api.nvim_echo({ { "", "None" } }, false, {})

            if obj.code == 0 then
                vim.notify("QMK flash complete!", vim.log.levels.INFO)
            else
                local err = (obj.stderr and obj.stderr ~= "") and obj.stderr or obj.stdout or "Unknown error"
                vim.notify("Flash failed (exit " .. obj.code .. "):\n" .. err, vim.log.levels.ERROR)
            end
        end)
    )
end, { desc = "Compile and flash QMK firmware" })
