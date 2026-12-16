def app_version_parts
  header = File.read("./MikuMikuWorld/Version.h")
  %w[MAJOR MINOR PATCH BUILD].map do |part|
    header.match(/#define\s+MMW_APP_VERSION_#{part}\s+(\d+)/)&.[](1) ||
      abort("MMW_APP_VERSION_#{part} not found")
  end
end

def app_version
  app_version_parts[0, 3].join(".")
end

def windows_version
  app_version_parts.join(".")
end

def update_version_define(header, name, value)
  pattern = /#define\s+#{name}\s+\d+/
  abort "#{name} not found" unless header.match?(pattern)
  header.gsub(pattern, "#define #{name} #{value}")
end

task "build:msbuild" do
  puts "Running msbuild"
  sh "msbuild /p:Configuration=Release /p:Platform=x64"
end

task "build:copy", [:configuration] do |_, args|
  require "fileutils"

  configuration = args[:configuration] || "Release"
  abort "Unknown build configuration" unless %w[Debug Release].include?(configuration)
  source = "x64/#{configuration}"
  puts "Building build/"

  # A previous staging folder may also hold a user's working copy or release notes.
  abort "Move the previous build/ directory aside before packaging" if File.exist?("build") && !Dir.empty?("build")
  # Never package local settings, presets, autosaves or other files from a used installation.
  dest = "build/MikuMikuWorld"
  FileUtils.mkdir_p dest
  %w[MikuMikuWorld.exe MikuMikuWorld.Updater.exe libcrypto-3-x64.dll libssl-3-x64.dll].each do |file|
    FileUtils.cp "#{source}/#{file}", dest
  end
  FileUtils.cp_r "MikuMikuWorld/res", dest
  %w[ffmpeg.exe README.txt].each do |file|
    next unless File.file?("#{source}/tools/#{file}")
    FileUtils.mkdir_p "#{dest}/tools"
    FileUtils.cp "#{source}/tools/#{file}", "#{dest}/tools"
  end
end

task "build:installer" do
  puts "Building installer"
  sh "powershell.exe", "-NoProfile", "-NonInteractive", "-File", "scripts/Build-UninstallList.ps1",
     "-Source", "build/MikuMikuWorld", "-Output", "x64/uninstall-files.nsh"
  installer = File.read("./installerBase.nsi")
  File.write(
    "./installer.nsi",
    installer
      .gsub(/{version}/, app_version)
      .gsub(/{windows_version}/, windows_version)
  )

  candidates = []
  exts = ENV["PATHEXT"]&.split(";") || [""]
  ENV["PATH"].to_s.split(File::PATH_SEPARATOR).each do |dir|
    exts.each do |ext|
      candidates << File.join(dir, "makensis#{ext}")
    end
  end

  candidates << "C:/Program Files (x86)/NSIS/makensis.exe"
  candidates << "C:/Program Files/NSIS/makensis.exe"

  makensis = candidates.find { |p| File.file?(p) }

  abort "makensis not found" unless makensis

  sh %("#{makensis}" installer.nsi)
end

portable_zip = "MMW4UC-by-Monchi.zip"

task "build:zip" do
  # 7-Zip adds to existing archives, which could reintroduce old skin paths.
  abort "Archive already exists: #{portable_zip}" if File.exist?("build/#{portable_zip}")
  sh "powershell.exe", "-NoProfile", "-NonInteractive", "-File", "scripts/Get-PackageFiles.ps1",
     "-Source", "build/MikuMikuWorld", "-ValidateOnly"
  sh "7z a -tzip #{portable_zip} MikuMikuWorld", { chdir: "build" }
end

task "build:updates" do
  sh "powershell.exe", "-NoProfile", "-NonInteractive", "-File", "scripts/Build-Updates.ps1",
     "-Source", "build/MikuMikuWorld", "-Output", "build"
  sh File.join(ENV.fetch("SystemRoot"), "Microsoft.NET/Framework64/v4.0.30319/csc.exe").tr("/", "\\"),
     "/nologo", "/target:exe", "/platform:x64", "/reference:System.IO.Compression.dll,System.Web.Extensions.dll",
     '/out:x64\UpdaterTests.exe', 'MikuMikuWorld\Updater\Packages.cs', 'MikuMikuWorld\Updater\EditorStartup.cs',
     'MikuMikuWorld\Updater\UpdateTransaction.cs', 'tests\UpdaterTests.cs'
  sh 'x64\UpdaterTests.exe', "build"
end

desc "List manual downloads and updater assets without building or changing Git"
task "release:files" do
  require "json"
  index = "mmw-update.json"
  manifest = JSON.parse(File.binread("build/#{index}"))
  packages = manifest.fetch("Packages").map { |package| package.fetch("Name") }
  abort "Unexpected package name" unless packages.all? { |name| name.match?(/\Ammw-update-[a-z0-9]+\.zip\z/) }
  manual = [portable_zip]
  installer = "mmw4uc-#{app_version}-setup.exe"
  manual << installer if File.file?("build/#{installer}")
  updater = [index] + packages.sort
  files = (manual + updater).map { |name| "build/#{name}" }
  files.each { |file| abort "Missing asset: #{file}" unless File.file?(file) }
  puts "Manual downloads", manual, "In-app updates", updater
  if (output = ENV["GITHUB_OUTPUT"])
    File.open(output, "a") { |f| f.puts "assets<<EOF", files, "EOF" }
  end
end

task "build" => %w[build:msbuild build:copy build:installer build:zip build:updates release:files]

def translation_entries(path, strict: false)
  entries = {}
  File.foreach(path, encoding: "bom|utf-8").with_index(1) do |line, number|
    line = line.strip
    next if line.empty? || line.start_with?("#")
    key, value = line.split(",", 2).map(&:strip)
    if strict
      abort "#{path}:#{number}: invalid entry" if key.empty? || value.nil?
      abort "#{path}:#{number}: duplicate key #{key}" if entries.key?(key)
    end
    entries[key] = value if value
  end
  entries
end

task "check:translation" do
  dir = "./MikuMikuWorld/res/i18n"
  keys = translation_entries("#{dir}/.template.csv", strict: true).keys
  abort "Empty translation template" if keys.empty?
  required = %w[en ja]
  reference = nil
  languages = Dir.glob("#{dir}/*.csv").map { |file| File.basename(file, ".csv") }
  (required | languages).each do |lang|
    path = "#{dir}/#{lang}.csv"
    entries = translation_entries(path, strict: required.include?(lang))
    missing = keys.select { |key| entries[key].to_s.empty? }
    if required.include?(lang)
      extra = entries.keys - keys
      abort "#{path}: missing or empty: #{missing.join(', ')}" unless missing.empty?
      abort "#{path}: unknown: #{extra.join(', ')}" unless extra.empty?
      # Compare printf arguments in call order, ignoring escaped percent signs.
      formats = entries.transform_values { |value| value.gsub("%%", "").scan(/%[-+0# .*0-9]*[hljztL]*[a-zA-Z]/) }
      reference ||= formats
      keys.each do |key|
        abort "#{path}: incompatible format for #{key}" unless formats[key] == reference[key]
      end
    end
    coverage = (100.0 * (keys.size - missing.size) / keys.size).round(2)
    puts "#{lang}: #{coverage}%"
    if (output = ENV["GITHUB_OUTPUT"])
      File.write(output, "coverage_#{lang}=#{coverage}\n", mode: "a")
    end
  end
end

task "check" => %w[check:translation]

task "update", [:version] do |t, args|
  abort "version is required" unless args[:version]

  version_raw = args[:version].sub(/\Av/i, "")
  version = version_raw.sub(/[^0-9.].*/, "").split(".")
  abort "version must be MAJOR.MINOR.PATCH[.BUILD]" unless (3..4).cover?(version.size)
  abort "version must be numeric" unless version.all? { |part| part.match?(/\A\d+\z/) }
  version << "0" while version.size < 4

  puts "Update: v#{version_raw} (#{version.join(".")})"
  header = File.read("./MikuMikuWorld/Version.h")
  %w[MAJOR MINOR PATCH BUILD].each_with_index do |part, index|
    header = update_version_define(header, "MMW_APP_VERSION_#{part}", version[index])
  end
  File.write("./MikuMikuWorld/Version.h", header)

  puts "Updated Version.h. Review and commit the change before creating a release tag."
end

task "action:version" do
  require "open3"

  ref = ENV["GITHUB_REF"] or abort "GITHUB_REF not set"
  tag = ref.split("/").last

  version_raw = app_version

  if tag.include?("-preview")
    body, status = Open3.capture2("git", "log", "-1", "--pretty=%b")
    abort "git log failed" unless status.success?

    prerelease = "true"
    release_body = body.strip
  else
    tags, status = Open3.capture2("git", "tag", "--sort=-creatordate")
    abort "git tag failed" unless status.success?

    prev_tag = tags
    .lines
    .map(&:strip)
    .reject { |t| t.start_with?(tag) || t.match?("v.+-.+") }
    .first or ""

    prerelease = "false"
    release_body = <<~BODY
      Download "mmw4uc-#{version_raw}-setup.exe" or "#{portable_zip}".
      The mmw-update-* files and mmw-update.json are for the in-app updater.

      Full Changelog: #{prev_tag}..#{tag}
    BODY
  end

  github_output = ENV["GITHUB_OUTPUT"] or abort "GITHUB_OUTPUT not set"

  File.open(github_output, "a") do |f|
    f.puts "prerelease=#{prerelease}"
    f.puts "body<<EOF"
    f.puts release_body
    f.puts "EOF"
  end
end
